/**
 * @file OpenGLSceneSession.hpp
 * @brief One scene drawn by a renderer on a real OpenGL device, shared by the frame tests and the frame benchmarks.
 */

#pragma once

#include <Renderer/Backend/StartWithTestDevice.hpp>
#include <Renderer/Execution/Renderer.hpp>
#include <Renderer/Execution/RendererSession.hpp>

#include <Integration/Frame/ForwardTestShaders.hpp>
#include <Integration/Frame/OpenGLSceneProbes.hpp>

#include <RHIOpenGL/RHIOpenGLModule.hpp>

#include <Algo/Find.hpp>
#include <Core/NonCopyable.hpp>
#include <HAL/PlatformTime.hpp>
#include <Maths/Matrix.hpp>
#include <Maths/Scalar.hpp>
#include <Meta/Reflection.hpp>
#include <Rendering/RenderSnapshotStream.hpp>
#include <Rendering/SceneExtractor.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

#include <format>

namespace Lumen
{

namespace Tests
{

    /**
     * @struct FSceneObject
     * @brief One drawn mesh and where it stands; without a surface it takes the triangle test shaders.
     */
    struct FSceneObject final
    {
        FSimpleMeshData Mesh;
        Maths::FVec3f Position{};
        TOptional<FSurfaceDesc> Surface{};
        Float32 Yaw          = 0.0F; /**< Turn around the vertical axis, in radians. */
        ERenderCullMode Cull = ERenderCullMode::Back;
    };

    /**
     * @struct FSceneCamera
     * @brief The point of view of a scene; the default one looks straight down from three meters.
     */
    struct FSceneCamera final
    {
        Maths::FVec3f Position{ 0.0F, 3.0F, 0.0F };
        Maths::FVec3f Target{ 0.0F, 0.0F, 0.01F };
        Float32 FieldOfView = 60.0F; /**< Vertical, in degrees. */
    };

    /**
     * @struct FScene
     * @brief What is drawn: the objects, the camera and the light.
     */
    struct FScene
    {
        TVector<FSceneObject> Objects;
        /** Empty draws with the default camera of the renderer. */
        TOptional<FSceneCamera> Camera{ FSceneCamera{} };
        FRenderEnvironment Environment{};
        /** Radiance of the whole sky; empty keeps the sky of the environment. */
        TOptional<Maths::FVec3f> UniformSky{ Maths::FVec3f{ 0.0F } };
    };

    /** @brief Environment with neither sun nor cloud: what is lit, is lit by the sky or by itself. */
    [[nodiscard]] inline FRenderEnvironment MakeDarkEnvironment () noexcept
    {
        FRenderEnvironment Environment;
        Environment.SunColor      = Maths::FVec3f{ 0.0F };
        Environment.CloudCoverage = 0.0F;
        Environment.Generation    = 1ULL;
        return Environment;
    }

    /** @brief Environment lit by a sun of irradiance InColor toward InDirection, without a cloud. */
    [[nodiscard]] inline FRenderEnvironment MakeSunEnvironment ( const Maths::FVec3f &InDirection,
                                                                 const Maths::FVec3f &InColor ) noexcept
    {
        FRenderEnvironment Environment = MakeDarkEnvironment();
        Environment.SunDirection       = InDirection.Normalize();
        Environment.SunColor           = InColor;
        return Environment;
    }

    /** @brief A surface that is neither metallic nor transparent. */
    [[nodiscard]] inline TOptional<FSurfaceDesc> MakeMatteSurface ( const Maths::FVec3f &InColor,
                                                                    const Float32 InRoughness = 1.0F ) noexcept
    {
        return TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = InColor, .Roughness = InRoughness } };
    }

    /** @brief A polished metal sphere facing a wide sun behind the camera: its center reflects the disc, the rest nothing. */
    [[nodiscard]] inline FScene MakeMirrorSphereScene ()
    {
        FScene Scene;
        Scene.Objects.push_back( { .Mesh    = MakeSphereMesh( 1.0F, 32U, 16U ),
                                   .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{
                                       .BaseColor = Maths::FVec3f{ 1.0F }, .Metallic = 1.0F, .Roughness = 0.0F } } } );
        Scene.Camera.Emplace( FSceneCamera{ .Position = { 0.0F, 0.0F, 3.0F }, .Target = Maths::FVec3f{ 0.0F } } );
        Scene.Environment                     = MakeSunEnvironment( { 0.0F, 0.0F, 1.0F }, Maths::FVec3f{ 5.0F } );
        Scene.Environment.SunCosAngularRadius = 0.99F;
        return Scene;
    }

    /** @brief Description of a session that starts on InTechnique, with the shader sets it needs. */
    [[nodiscard]] inline FRendererDesc MakeSessionDesc ( const ERenderTechnique InTechnique,
                                                         const FRenderSettings &InSettings = {} )
    {
        FRendererDesc Desc;
        Desc.Technique     = InTechnique;
        Desc.Settings      = InSettings;
        Desc.RasterShaders = GetRasterShaders();
        if ( InTechnique == ERenderTechnique::PathTracing )
        {
            Desc.PathTracingShaders = GetPathTracingShaders();
        }
        return Desc;
    }

    /**
     * @class FSceneSession
     * @brief A renderer drawing one scene on its own OpenGL device; any step that fails throws with its reason.
     */
    class FSceneSession final : public FNonCopyable
    {
    public:

        /**
         * @brief Starts the renderer InDesc describes and gives it InScene.
         * @param InDesc The session completes the stream, the backend and the capacities; an empty readback becomes the size
         *        of the extent.
         */
        FSceneSession ( const FScene &InScene, FRendererDesc InDesc )
            : Extent( InDesc.Extent ), Device( CreateOpenGLTestDevice() ),
              Stream( { .TransformCapacity = InScene.Objects.size() + 1ULL,
                        .MeshCapacity      = InScene.Objects.size() + 1ULL,
                        .CameraCapacity    = 1ULL } ),
              Extractor( Stream )
        {
            Transforms.push_back( { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible } );
            TVector<const FSimpleMeshData *> Registered;
            for ( const FSceneObject &Object : InScene.Objects )
            {
                AddObject( Object, Registered );
            }
            if ( InScene.Camera )
            {
                Camera.Emplace( MakeCamera( *InScene.Camera ) );
            }
            Publish();

            LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( InScene.Environment ) );
            FRendererInternalAccess::SetUniformSkyOverrideForTest( Renderer, InScene.UniformSky );

            InDesc.SnapshotStream = &Stream;
            InDesc.Backend        = ERendererBackend::OpenGL;
            InDesc.ProxyCapacity  = InScene.Objects.size() + 1ULL;
            InDesc.AssetCapacity  = InScene.Objects.size() + 1ULL;
            if ( InDesc.Readback.Capacity == 0ULL )
            {
                InDesc.Readback.Capacity = GetImageBytes();
            }
            const TExpected<void, FRendererError> Started = StartWithTestDevice( Renderer, Device, InDesc );
            LUMEN_CHECK_MSG( Started.HasValue(), Started ? FString{} : FString( Started.Error().Message ) );
        }

    public:

        [[nodiscard]] FRenderer &GetRenderer () noexcept
        {
            return Renderer;
        }

        [[nodiscard]] const RHI::IRHIDevice &GetDevice () const noexcept
        {
            return *Device;
        }

        /** @brief Latest status of the render thread. */
        [[nodiscard]] const FRenderFrameStatus &GetStatus () noexcept
        {
            Renderer.SwapStatusBuffers();
            return Renderer.GetStatus();
        }

        /** @brief Changes the size of the image; the camera keeps its aspect ratio until it is moved. */
        void Resize ( const FRenderExtent3D &InExtent )
        {
            Extent = InExtent;
            LUMEN_CHECK_HAS_VALUE( Renderer.RequestResize( InExtent ) );
        }

        /** @brief Shows the scene from another point of view. */
        void MoveCamera ( const FSceneCamera &InCamera )
        {
            Camera.Emplace( MakeCamera( InCamera ) );
            Publish();
        }

        /** @brief Moves one object of the scene. */
        void MoveObject ( const USize InIndex, const Maths::FVec3f &InPosition )
        {
            Transforms[InIndex + 1ULL].WorldTransform = Maths::FMat4x4f::Translate( InPosition );
            Publish();
        }

        /**
         * @brief Requests frames until InIsDone answers true for the status of the render thread.
         * @details The pending index is requested again on every poll: a frame still running drops the request, and the next
         *          one is what makes the render thread probe its completion. Waiting for a frame before asking for the next
         *          would block both threads.
         * @param InIsDone Callable `( const FRenderFrameStatus & ) -> Bool`.
         * @param InWait Callable `() -> void`, between two polls.
         */
        template <typename TIsDone, typename TWait> void Pump ( const TIsDone &InIsDone, const TWait &InWait )
        {
            const Float64 Deadline = HAL::FPlatformTime::Seconds() + SampleWaitTimeoutSeconds;
            UInt64 NextFrameIndex  = GetStatus().LastConsumedFrame + 1ULL;
            while ( HAL::FPlatformTime::Seconds() < Deadline )
            {
                static_cast<void>( Renderer.RequestRender( NextFrameIndex ) );
                const FRenderFrameStatus &Status = GetStatus();
                if ( Status.Result == ERenderFrameResult::RHIError or Status.Result == ERenderFrameResult::GraphError or
                     Status.Result == ERenderFrameResult::CapacityExceeded )
                {
                    const TOptional<FRendererError> &Error = Renderer.GetLastError();
                    LUMEN_CHECK_MSG( false, std::format( "A frame failed ({}): {}", Meta::EnumName( Status.Result ),
                                                         Error ? FStringView( Error->Message ) : FStringView{} ) );
                }
                if ( InIsDone( Status ) )
                {
                    return;
                }
                if ( Status.LastConsumedFrame >= NextFrameIndex )
                {
                    ++NextFrameIndex;
                }
                InWait();
            }
            LUMEN_CHECK_MSG( false, "The frames did not complete in time." );
        }

        /** @brief Same, asleep between two polls. */
        template <typename TIsDone> void Pump ( const TIsDone &InIsDone )
        {
            Pump( InIsDone, [] () noexcept
            {
                HAL::FPlatformTime::Sleep( 0.001 );
            } );
        }

        /** @brief Draws InCount more frames, until an image of the current extent has been read back after them. */
        void RenderFrames ( const UInt64 InCount )
        {
            const UInt64 LastFrame = GetStatus().LastConsumedFrame + InCount;
            const UInt64 ByteCount = GetImageBytes();
            Pump( [LastFrame, ByteCount] ( const FRenderFrameStatus &InStatus ) noexcept -> Bool
            {
                return InStatus.LastConsumedFrame >= LastFrame and InStatus.ReadbackByteCount == ByteCount;
            } );
        }

        /** @brief Path traces until the image holds InCount samples per pixel and has been read back. */
        void RenderSamples ( const UInt64 InCount )
        {
            Pump( [InCount] ( const FRenderFrameStatus &InStatus ) noexcept -> Bool
            {
                return InStatus.ExtensionFrameCount >= InCount and InStatus.ReadbackByteCount > 0ULL;
            } );
        }

        /**
         * @brief Ends the session and returns the last image, in RGBA8 rows from the bottom one.
         * @details The image is read once the render thread is joined: requests still queued write to the same memory.
         */
        [[nodiscard]] TVector<Byte> Finish ()
        {
            Renderer.RequestStop();
            Renderer.Join();
            LUMEN_CHECK_TRUE( Renderer.DrainAssetFailures().empty() );
            const auto Readback = Renderer.GetReadbackData();
            LUMEN_CHECK_HAS_VALUE( Readback );
            return { Readback->begin(), Readback->end() };
        }

    private:

        static constexpr FRenderProxyId CameraProxy{ 1ULL };

        [[nodiscard]] UInt64 GetImageBytes () const noexcept
        {
            return static_cast<UInt64>( Extent.Width ) * Extent.Height * 4ULL;
        }

        /** @brief Registers the material of one object, and its mesh when no object before it has the same. */
        void AddObject ( const FSceneObject &InObject, TVector<const FSimpleMeshData *> &InOutRegistered )
        {
            const auto Known = Algo::FindIf( InOutRegistered, [&InObject] ( const FSimpleMeshData *const InMesh ) noexcept -> Bool
            {
                return *InMesh == InObject.Mesh;
            } );
            const USize MeshIndex =
                Known != nullptr ? static_cast<USize>( Known - InOutRegistered.data() ) : InOutRegistered.size();
            const FRenderGeometryId Geometry{ MeshIndex + 1ULL };
            if ( Known == nullptr )
            {
                InOutRegistered.push_back( &InObject.Mesh );
                LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = Geometry,
                                                                    .Positions = InObject.Mesh.Positions,
                                                                    .Colors    = InObject.Mesh.Colors,
                                                                    .Normals   = InObject.Mesh.Normals,
                                                                    .Indices   = InObject.Mesh.Indices } ) );
            }

            const FRenderMaterialId Material{ Meshes.size() + 1ULL };
            FRenderMaterialAssetDesc MaterialDesc{
                .Id = Material, .Shaders = {}, .Surface = InObject.Surface, .Cull = InObject.Cull };
            if ( not InObject.Surface )
            {
                MaterialDesc.Shaders = MakeShared<const FRenderShaderSet>( MakeTriangleShaders() );
            }
            LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial( MaterialDesc ) );

            const FRenderProxyId Proxy{ CameraProxy.GetValue() + Transforms.size() };
            Meshes.push_back( { .ProxyId        = Proxy,
                                .GeometryId     = Geometry,
                                .MaterialId     = Material,
                                .TransformIndex = Transforms.size(),
                                .Flags          = ERenderMeshFlags::Visible } );
            Transforms.push_back(
                { .ProxyId        = Proxy,
                  .WorldTransform = Maths::FMat4x4f::Translate( InObject.Position ) * Maths::FMat4x4f::RotateY( InObject.Yaw ),
                  .Flags          = ERenderTransformFlags::Visible } );
        }

        /* */

        [[nodiscard]] FRenderCameraRecord MakeCamera ( const FSceneCamera &InCamera ) const noexcept
        {
            const Float32 AspectRatio = static_cast<Float32>( Extent.Width ) / static_cast<Float32>( Extent.Height );
            return { .ProxyId = CameraProxy,
                     .View    = Maths::FMat4x4f::LookAt( InCamera.Position, InCamera.Target, Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
                     .Projection = Maths::FMat4x4f::Perspective( InCamera.FieldOfView * Maths::DegToRad<Float32>, AspectRatio,
                                                                 0.1F, 100.0F ),
                     .Flags      = ERenderCameraFlags::Active };
        }

        /* */

        /** @brief Publishes the scene as it is now: the next frame requested shows it. */
        void Publish ()
        {
            LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                        .FrameIndex = ++SnapshotIndex,
                                                        .Transforms = Transforms,
                                                        .Meshes     = Meshes,
                                                        .Cameras    = Camera ? TSpan<const FRenderCameraRecord>{ &*Camera, 1ULL }
                                                                             : TSpan<const FRenderCameraRecord>{} } ) );
        }

    private:

        FRenderExtent3D Extent;
        TSharedRef<RHI::IRHIDevice> Device;
        FRenderSnapshotStream Stream;
        FSceneExtractor Extractor;
        TVector<FRenderTransformRecord> Transforms;
        TVector<FRenderMeshRecord> Meshes;
        TOptional<FRenderCameraRecord> Camera;
        UInt64 SnapshotIndex = 0ULL;
        /** Last, so that its thread ends before what it reads. */
        FRenderer Renderer;
    };

    /** @brief Path traces InScene up to the sample target of InSettings and returns the image. */
    [[nodiscard]] inline TVector<Byte> RenderPathTracedScene ( const FScene &InScene, const FPathTracingDesc &InSettings )
    {
        FSceneSession Session( InScene, MakeSessionDesc( ERenderTechnique::PathTracing, { .PathTracing = InSettings } ) );
        Session.RenderSamples( InSettings.TargetSamples );
        return Session.Finish();
    }

} // namespace Tests

} // namespace Lumen

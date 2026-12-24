/**
 * @file PathTracingOpenGLTests.cpp
 * @brief Headless OpenGL 64x64 radiometric and robustness tests for the path tracing pass.
 */

#include <Renderer/Backend/StartWithTestDevice.hpp>
#include <Renderer/Execution/Renderer.hpp>
#include <Renderer/Execution/RendererSession.hpp>

#include <Integration/Frame/ForwardTestShaders.hpp>
#include <Integration/Frame/PostFeatureProbes.hpp>

#include <RHIOpenGL/RHIOpenGLModule.hpp>

#include <ShaderCompiler/ShaderProgramLoader.hpp>

#include <Filesystem/Path.hpp>
#include <HAL/PlatformTime.hpp>
#include <Maths/Scalar.hpp>
#include <Rendering/RenderSnapshotStream.hpp>
#include <Rendering/SceneExtractor.hpp>
#include <Templates/Array.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

#include <cmath>
#include <cstddef>
#include <utility>

namespace Lumen
{

namespace
{

    constexpr UInt32 TestExtentSize = 64U;
    /** @brief Stall budget for GPU frame waits: on a cold cache llvmpipe compiles the PT kernels on first use. */
    constexpr Float64 SampleWaitTimeoutSeconds = 60.0;

    struct FSimpleMeshData final
    {
        TVector<Maths::FVec3f> Positions;
        TVector<Maths::FVec3f> Normals;
        TVector<UInt32> Indices;
    };

    [[nodiscard]] FSimpleMeshData MakePlaneMesh ( const Float32 InHalfExtent ) noexcept
    {
        FSimpleMeshData Mesh;
        Mesh.Positions = {
            Maths::FVec3f{ -InHalfExtent, 0.0F, -InHalfExtent },
            Maths::FVec3f{ InHalfExtent, 0.0F, -InHalfExtent },
            Maths::FVec3f{ InHalfExtent, 0.0F, InHalfExtent },
            Maths::FVec3f{ -InHalfExtent, 0.0F, InHalfExtent },
        };
        Mesh.Normals = {
            Maths::FVec3f{ 0.0F, 1.0F, 0.0F },
            Maths::FVec3f{ 0.0F, 1.0F, 0.0F },
            Maths::FVec3f{ 0.0F, 1.0F, 0.0F },
            Maths::FVec3f{ 0.0F, 1.0F, 0.0F },
        };
        Mesh.Indices = { 0U, 2U, 1U, 0U, 3U, 2U };
        return Mesh;
    }

    [[nodiscard]] FSimpleMeshData
    MakeSphereMesh ( const Float32 InRadius, const UInt32 InSlices = 24U, const UInt32 InStacks = 12U ) noexcept
    {
        FSimpleMeshData Mesh;
        for ( UInt32 Stack = 0U; Stack <= InStacks; ++Stack )
        {
            const Float32 V      = static_cast<Float32>( Stack ) / static_cast<Float32>( InStacks );
            const Float32 Phi    = V * Maths::Pi<Float32>;
            const Float32 SinPhi = Maths::Sin( Phi );
            const Float32 CosPhi = Maths::Cos( Phi );

            for ( UInt32 Slice = 0U; Slice <= InSlices; ++Slice )
            {
                const Float32 U        = static_cast<Float32>( Slice ) / static_cast<Float32>( InSlices );
                const Float32 Theta    = U * Maths::TwoPi<Float32>;
                const Float32 CosTheta = Maths::Cos( Theta );
                const Float32 SinTheta = Maths::Sin( Theta );

                const Maths::FVec3f Normal{ SinPhi * CosTheta, CosPhi, SinPhi * SinTheta };
                Mesh.Normals.push_back( Normal );
                Mesh.Positions.push_back( Normal * InRadius );
            }
        }

        const UInt32 RingStride = InSlices + 1U;
        for ( UInt32 Stack = 0U; Stack < InStacks; ++Stack )
        {
            for ( UInt32 Slice = 0U; Slice < InSlices; ++Slice )
            {
                const UInt32 First  = Stack * RingStride + Slice;
                const UInt32 Second = First + RingStride;

                /**
                 * INFO: Counter-clockwise seen from the outside (engine winding contract): the geometric
                 *       normal of every triangle points out of the sphere.
                 */
                Mesh.Indices.push_back( First );
                Mesh.Indices.push_back( First + 1U );
                Mesh.Indices.push_back( Second );

                Mesh.Indices.push_back( Second );
                Mesh.Indices.push_back( First + 1U );
                Mesh.Indices.push_back( Second + 1U );
            }
        }
        return Mesh;
    }

    [[nodiscard]] Maths::FVec3f ExpectedDisplayColor ( const Maths::FVec3f &InLinearRadiance,
                                                       const Float32 InExposure = 1.0F ) noexcept
    {
        const auto TonemapChannel = [] ( const Float32 InValue ) noexcept -> Float32
        {
            const Float32 Radiance = Maths::Max( InValue, 0.0F );
            return Maths::Clamp(
                ( Radiance * ( 2.51F * Radiance + 0.03F ) ) / ( Radiance * ( 2.43F * Radiance + 0.59F ) + 0.14F ), 0.0F, 1.0F );
        };
        const auto ToSrgbChannel = [] ( const Float32 InLinear ) noexcept -> Float32
        {
            if ( InLinear <= 0.0031308F )
            {
                return InLinear * 12.92F;
            }
            return 1.055F * std::pow( InLinear, 1.0F / 2.4F ) - 0.055F;
        };

        return Maths::FVec3f{
            ToSrgbChannel( TonemapChannel( InLinearRadiance.X * InExposure ) ),
            ToSrgbChannel( TonemapChannel( InLinearRadiance.Y * InExposure ) ),
            ToSrgbChannel( TonemapChannel( InLinearRadiance.Z * InExposure ) ),
        };
    }

    [[nodiscard]] Maths::FVec3f ReadPixelRgb ( TSpan<const Byte> InReadback, const UInt32 InX, const UInt32 InY ) noexcept
    {
        const USize Offset = ( static_cast<USize>( InY ) * TestExtentSize + static_cast<USize>( InX ) ) * 4ULL;
        const auto ToFloat = [] ( const Byte InByte ) noexcept -> Float32
        {
            return static_cast<Float32>( InByte ) / 255.0F;
        };
        return { ToFloat( InReadback[Offset] ), ToFloat( InReadback[Offset + 1ULL] ), ToFloat( InReadback[Offset + 2ULL] ) };
    }

    [[nodiscard]] Float32 Luminance ( const Maths::FVec3f &InColor ) noexcept
    {
        return 0.2126F * InColor.X + 0.7152F * InColor.Y + 0.0722F * InColor.Z;
    }

    /** @brief Starts the renderer on the test device; a refusal fails the test with the reason the driver or the RHI gave. */
    void StartOrReport ( FRenderer &InOutRenderer, const TSharedRef<RHI::IRHIDevice> &InDevice, const FRendererDesc &InDesc )
    {
        const TExpected<void, FRendererError> Started = StartWithTestDevice( InOutRenderer, InDevice, InDesc );
        LUMEN_CHECK_MSG( Started.HasValue(), Started ? FString{} : FString( Started.Error().Message ) );
    }

    /** @brief Variance of the displayed luminance over the central quarter of the image. */
    [[nodiscard]] Float32 ComputeCenterVariance ( const TSpan<const Byte> InReadback ) noexcept
    {
        constexpr UInt32 First      = TestExtentSize / 4U;
        constexpr UInt32 Last       = First + TestExtentSize / 2U;
        constexpr Float32 PixelArea = static_cast<Float32>( ( Last - First ) * ( Last - First ) );

        Float32 Mean       = 0.0F;
        Float32 SquareMean = 0.0F;
        for ( UInt32 Y = First; Y < Last; ++Y )
        {
            for ( UInt32 X = First; X < Last; ++X )
            {
                const Float32 Luma = Luminance( ReadPixelRgb( InReadback, X, Y ) );
                Mean += Luma / PixelArea;
                SquareMean += Luma * Luma / PixelArea;
            }
        }
        return Maths::Max( SquareMean - Mean * Mean, 0.0F );
    }

    /**
     * INFO: Re-request the pending frame index on every poll: a still-running previous frame drops
     *       the command (backpressure), so the fresh request is what re-arms the render thread's
     *       completion probe. Serializing on LastConsumedFrame before requesting the next frame
     *       would interlock both threads (the forward OpenGL test uses the same re-request shape).
     */
    void RenderTargetSamples ( FRenderer &InRenderer, const UInt64 InTargetSamples )
    {
        const Float64 Deadline = HAL::FPlatformTime::Seconds() + SampleWaitTimeoutSeconds;
        UInt64 NextFrameIndex  = 1ULL;
        while ( HAL::FPlatformTime::Seconds() < Deadline )
        {
            static_cast<void>( InRenderer.RequestRender( NextFrameIndex ) );
            InRenderer.SwapStatusBuffers();
            const FRenderFrameStatus &Status = InRenderer.GetStatus();
            if ( Status.Result == ERenderFrameResult::RHIError or Status.Result == ERenderFrameResult::GraphError or
                 Status.Result == ERenderFrameResult::CapacityExceeded )
            {
                break;
            }
            if ( Status.ExtensionFrameCount >= InTargetSamples and Status.ReadbackByteCount > 0ULL )
            {
                return;
            }
            if ( Status.LastConsumedFrame >= NextFrameIndex )
            {
                ++NextFrameIndex;
            }
            HAL::FPlatformTime::Sleep( 0.001 );
        }
        LUMEN_CHECK_MSG( false, "OpenGL path tracing samples did not complete in time." );
    }

    [[nodiscard]] TSharedRef<RHI::IRHIDevice> CreateOpenGLTestDevice ()
    {
        const auto Module = RHIOpenGL::CreateRHIOpenGLModule();
        LUMEN_CHECK_HAS_VALUE( Module );
        const auto Device = ( *Module )->CreateDevice( RHI::FRHIDeviceDesc{} );
        LUMEN_CHECK_HAS_VALUE( Device );
        return *Device;
    }

    /**
     * INFO: The packaged Lumen/ tree sits beside this test binary (build-time copy). The loader
     *       scans the programs directory, classifies stages by reflected bindings and compiles
     *       them through FShaderCompiler — no shader filename is ever named in this file.
     *       Compiled once and shared by every OpenGL test of this binary.
     */
    [[nodiscard]] const FRenderPathTracingShaderSet &GetPathTracingShaders ()
    {
        static const FRenderPathTracingShaderSet Shaders = [] () -> FRenderPathTracingShaderSet
        {
            const TOptional<Filesystem::FPath> ExecutableDirectory = Filesystem::GetExecutableDirectory();
            LUMEN_CHECK( ExecutableDirectory );

            FShaderProgramLoaderConfig Config;
            Config.SearchRoots.push_back( ExecutableDirectory->ToString() );

            FShaderProgramLoader Loader( std::move( Config ) );
            FPathTracingProgramDesc Program;
            Program.Name                             = "PathTracing";
            Program.ProgramsDirectory                = "Lumen/PathTracing/Programs";
            const FPathTracingShaderSetResult Result = Loader.LoadPathTracingShaderSet( Program );
            if ( not Result ) [[unlikely]]
            {
                FString Message = "Path tracing shader set failed to compile: ";
                Message += Result.Error().Message;
                LUMEN_CHECK_MSG( false, Message );
            }
            return **Result;
        }();
        return Shaders;
    }

    /**
     * @brief Starts on one technique, switches to the other on the real OpenGL device and returns the final readback.
     * @details The frame pump re-requests the pending index like RenderTargetSamples; the readback is only read after
     *          stop+join, when no queued frame can still overwrite it. A sun-lit white floor fills the whole view.
     */
    [[nodiscard]] TVector<Byte> RunOpenGLTechniqueSwitch ( const ERenderTechnique InStart, const ERenderTechnique InTarget )
    {
        const TSharedRef<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();
        const FSimpleMeshData Floor              = MakePlaneMesh( 10.0F );

        constexpr FRenderGeometryId FloorGeo{ 1ULL };
        constexpr FRenderMaterialId FloorMat{ 10ULL };
        constexpr FRenderProxyId CameraProxy{ 1ULL };
        constexpr FRenderProxyId FloorProxy{ 2ULL };

        const FRenderCameraRecord Camera{
            .ProxyId    = CameraProxy,
            .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ 0.0F, 3.0F, 3.6F }, Maths::FVec3f{ 0.0F, 0.0F, 0.2F },
                                                   Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
            .Projection = Maths::FMat4x4f::Perspective( 50.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
            .Flags      = ERenderCameraFlags::Active,
        };
        const FRenderTransformRecord Transforms[] = {
            { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
            { .ProxyId = FloorProxy, .WorldTransform = Maths::FMat4x4f::Identity(), .Flags = ERenderTransformFlags::Visible },
        };
        const FRenderMeshRecord Mesh{ .ProxyId        = FloorProxy,
                                      .GeometryId     = FloorGeo,
                                      .MaterialId     = FloorMat,
                                      .TransformIndex = 1ULL,
                                      .Flags          = ERenderMeshFlags::Visible };

        FRenderSnapshotStream Stream(
            { .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                    .FrameIndex = 1ULL,
                                                    .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                    .Meshes     = TSpan<const FRenderMeshRecord>{ &Mesh, 1ULL },
                                                    .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

        FRenderer Renderer;
        LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = FloorGeo,
                                                            .Positions = { Floor.Positions.data(), Floor.Positions.size() },
                                                            .Normals   = { Floor.Normals.data(), Floor.Normals.size() },
                                                            .Indices   = { Floor.Indices.data(), Floor.Indices.size() } } ) );
        LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
            { .Id      = FloorMat,
              .Shaders = {},
              .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.85F }, .Roughness = 1.0F } } } ) );

        const FRendererDesc Desc{
            .SnapshotStream     = &Stream,
            .Extent             = { TestExtentSize, TestExtentSize, 1U },
            .NativeWindow       = {},
            .Backend            = ERendererBackend::OpenGL,
            .CommandCapacity    = 64ULL,
            .Shaders            = MakeTriangleShaders(),
            .Technique          = InStart,
            .Settings           = { .PathTracing = { .MaxBounces = 2U, .TargetSamples = 0U } },
            .ProxyCapacity      = 8ULL,
            .AssetCapacity      = 8ULL,
            .Readback           = { TestExtentSize * TestExtentSize * 4ULL },
            .Feature            = {},
            .PathTracingShaders = GetPathTracingShaders(),
            .AllowedTechniques  = ERenderTechniqueMask::Raster | ERenderTechniqueMask::PathTracing,
        };
        StartOrReport( Renderer, Device, Desc );

        const auto PumpFrames = [&Renderer] ( const UInt64 InFirstFrame, const UInt64 InFrameCount,
                                              const ERenderTechnique InExpected ) -> UInt64
        {
            const Float64 Deadline  = HAL::FPlatformTime::Seconds() + SampleWaitTimeoutSeconds;
            UInt64 NextFrameIndex   = InFirstFrame;
            const UInt64 LastWanted = InFirstFrame + InFrameCount - 1ULL;
            while ( HAL::FPlatformTime::Seconds() < Deadline )
            {
                static_cast<void>( Renderer.RequestRender( NextFrameIndex ) );
                Renderer.SwapStatusBuffers();
                const FRenderFrameStatus &Status = Renderer.GetStatus();
                if ( Status.Result == ERenderFrameResult::RHIError or Status.Result == ERenderFrameResult::GraphError or
                     Status.Result == ERenderFrameResult::CapacityExceeded )
                {
                    break;
                }
                if ( Status.LastConsumedFrame >= LastWanted and Status.Technique == InExpected and
                     Status.ReadbackByteCount > 0ULL )
                {
                    return LastWanted + 1ULL;
                }
                if ( Status.LastConsumedFrame >= NextFrameIndex )
                {
                    ++NextFrameIndex;
                }
                HAL::FPlatformTime::Sleep( 0.001 );
            }
            LUMEN_CHECK_MSG( false, "OpenGL technique switch frames did not complete in time." );
            return LastWanted + 1ULL;
        };

        const UInt64 SwitchFrame = PumpFrames( 1ULL, 3ULL, InStart );
        LUMEN_CHECK_HAS_VALUE( Renderer.RequestTechnique( InTarget ) );
        static_cast<void>( PumpFrames( SwitchFrame, 6ULL, InTarget ) );
        LUMEN_CHECK_TRUE( Renderer.DrainAssetFailures().empty() );

        Renderer.RequestStop();
        Renderer.Join();
        const auto Readback = Renderer.GetReadbackData();
        LUMEN_CHECK_HAS_VALUE( Readback );
        return Readback ? TVector<Byte>( Readback->begin(), Readback->end() ) : TVector<Byte>{};
    }

    /**
     * @brief Accumulates a fixed sample budget on the real device, optionally under a post feature, and returns the readback.
     * @details The sun-lit floor fills the view; the optional post feature covers the left half with premultiplied red.
     */
    struct FPostFeaturePathTracingRun final
    {
        TVector<Byte> Readback;
        UInt64 SampleCount     = 0ULL;
        UInt64 PostRecordCount = 0ULL;
    };

    [[nodiscard]] FPostFeaturePathTracingRun RunPathTracingUnderPostFeature ( const Bool bInWithPostFeature )
    {
        const TSharedRef<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();
        const FSimpleMeshData Floor              = MakePlaneMesh( 10.0F );

        constexpr FRenderGeometryId FloorGeo{ 1ULL };
        constexpr FRenderMaterialId FloorMat{ 10ULL };
        constexpr FRenderProxyId CameraProxy{ 1ULL };
        constexpr FRenderProxyId FloorProxy{ 2ULL };

        const FRenderCameraRecord Camera{
            .ProxyId    = CameraProxy,
            .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ 0.0F, 3.0F, 3.6F }, Maths::FVec3f{ 0.0F, 0.0F, 0.2F },
                                                   Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
            .Projection = Maths::FMat4x4f::Perspective( 50.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
            .Flags      = ERenderCameraFlags::Active,
        };
        const FRenderTransformRecord Transforms[] = {
            { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
            { .ProxyId = FloorProxy, .WorldTransform = Maths::FMat4x4f::Identity(), .Flags = ERenderTransformFlags::Visible },
        };
        const FRenderMeshRecord Mesh{ .ProxyId        = FloorProxy,
                                      .GeometryId     = FloorGeo,
                                      .MaterialId     = FloorMat,
                                      .TransformIndex = 1ULL,
                                      .Flags          = ERenderMeshFlags::Visible };

        FRenderSnapshotStream Stream(
            { .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                    .FrameIndex = 1ULL,
                                                    .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                    .Meshes     = TSpan<const FRenderMeshRecord>{ &Mesh, 1ULL },
                                                    .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

        FRenderer Renderer;
        LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = FloorGeo,
                                                            .Positions = { Floor.Positions.data(), Floor.Positions.size() },
                                                            .Normals   = { Floor.Normals.data(), Floor.Normals.size() },
                                                            .Indices   = { Floor.Indices.data(), Floor.Indices.size() } } ) );
        LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
            { .Id      = FloorMat,
              .Shaders = {},
              .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.85F }, .Roughness = 1.0F } } } ) );

        const TSharedPtr<FQuadPostFeature> Quad = MakeShared<FQuadPostFeature>( ERenderShaderFormat::Source );
        FRendererDesc Desc;
        Desc.SnapshotStream       = &Stream;
        Desc.Extent               = { TestExtentSize, TestExtentSize, 1U };
        Desc.Backend              = ERendererBackend::OpenGL;
        Desc.CommandCapacity      = 64ULL;
        Desc.Technique            = ERenderTechnique::PathTracing;
        Desc.Settings.PathTracing = { .MaxBounces = 2U, .TargetSamples = 64U };
        Desc.ProxyCapacity        = 8ULL;
        Desc.AssetCapacity        = 8ULL;
        Desc.Readback             = { TestExtentSize * TestExtentSize * 4ULL };
        Desc.PathTracingShaders   = GetPathTracingShaders();
        if ( bInWithPostFeature )
        {
            Desc.PostFeatures.push_back( { .Name = "Quad", .Order = 0, .Feature = StaticCastSharedPtr<IRenderFeature>( Quad ) } );
        }
        StartOrReport( Renderer, Device, Desc );

        RenderTargetSamples( Renderer, 64ULL );
        Renderer.SwapStatusBuffers();
        const UInt64 Samples = Renderer.GetStatus().ExtensionFrameCount;
        Renderer.RequestStop();
        Renderer.Join();
        const auto Readback = Renderer.GetReadbackData();
        LUMEN_CHECK_HAS_VALUE( Readback );
        return { Readback ? TVector<Byte>( Readback->begin(), Readback->end() ) : TVector<Byte>{}, Samples, Quad->RecordCount };
    }

} // namespace

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, SphereCastsDarkerShadowOnSunlitFloor )
{
    const TSharedRef<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();
    const FSimpleMeshData Floor              = MakePlaneMesh( 10.0F );
    const FSimpleMeshData Sphere             = MakeSphereMesh( 0.7F );

    constexpr FRenderGeometryId FloorGeo{ 1ULL };
    constexpr FRenderGeometryId SphereGeo{ 2ULL };
    constexpr FRenderMaterialId FloorMat{ 10ULL };
    constexpr FRenderMaterialId SphereMat{ 11ULL };
    constexpr FRenderProxyId CameraProxy{ 1ULL };
    constexpr FRenderProxyId FloorProxy{ 2ULL };
    constexpr FRenderProxyId SphereProxy{ 3ULL };

    const FRenderCameraRecord Camera{
        .ProxyId    = CameraProxy,
        .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ 0.0F, 3.0F, 3.6F }, Maths::FVec3f{ 0.0F, 0.0F, 0.2F },
                                               Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
        .Projection = Maths::FMat4x4f::Perspective( 50.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
        .Flags      = ERenderCameraFlags::Active,
    };
    const FRenderTransformRecord Transforms[] = {
        { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
        { .ProxyId = FloorProxy, .WorldTransform = Maths::FMat4x4f::Identity(), .Flags = ERenderTransformFlags::Visible },
        { .ProxyId        = SphereProxy,
          .WorldTransform = Maths::FMat4x4f::Translate( Maths::FVec3f{ 0.0F, 1.1F, 0.0F } ),
          .Flags          = ERenderTransformFlags::Visible },
    };
    const FRenderMeshRecord Meshes[] = {
        { .ProxyId        = FloorProxy,
          .GeometryId     = FloorGeo,
          .MaterialId     = FloorMat,
          .TransformIndex = 1ULL,
          .Flags          = ERenderMeshFlags::Visible },
        { .ProxyId        = SphereProxy,
          .GeometryId     = SphereGeo,
          .MaterialId     = SphereMat,
          .TransformIndex = 2ULL,
          .Flags          = ERenderMeshFlags::Visible },
    };

    FRenderSnapshotStream Stream(
        { .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
    FSceneExtractor Extractor( Stream );
    LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                .FrameIndex = 1ULL,
                                                .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                .Meshes     = TSpan<const FRenderMeshRecord>{ Meshes },
                                                .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

    FRenderer Renderer;
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = FloorGeo,
                                                        .Positions = { Floor.Positions.data(), Floor.Positions.size() },
                                                        .Normals   = { Floor.Normals.data(), Floor.Normals.size() },
                                                        .Indices   = { Floor.Indices.data(), Floor.Indices.size() } } ) );
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = SphereGeo,
                                                        .Positions = { Sphere.Positions.data(), Sphere.Positions.size() },
                                                        .Normals   = { Sphere.Normals.data(), Sphere.Normals.size() },
                                                        .Indices   = { Sphere.Indices.data(), Sphere.Indices.size() } } ) );
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
        { .Id      = FloorMat,
          .Shaders = {},
          .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.85F }, .Roughness = 1.0F } } } ) );
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
        { .Id      = SphereMat,
          .Shaders = {},
          .Surface =
              TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.8F, 0.2F, 0.2F }, .Roughness = 0.8F } } } ) );

    FRenderEnvironment Env;
    Env.SunDirection  = Maths::FVec3f{ 0.0F, 1.0F, 0.0F };
    Env.SunColor      = Maths::FVec3f{ 4.0F, 4.0F, 4.0F };
    Env.CloudCoverage = 0.0F;
    Env.Generation    = 1ULL;
    LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( Env ) );
    FRendererInternalAccess::SetUniformSkyOverrideForTest( Renderer, TOptional<Maths::FVec3f>{ Maths::FVec3f{ 0.02F } } );

    const FRendererDesc Desc{
        .SnapshotStream     = &Stream,
        .Extent             = { TestExtentSize, TestExtentSize, 1U },
        .NativeWindow       = {},
        .Backend            = ERendererBackend::OpenGL,
        .CommandCapacity    = 64ULL,
        .Shaders            = {},
        .Technique          = ERenderTechnique::PathTracing,
        .Settings           = { .PathTracing = { .MaxBounces = 4U, .TargetSamples = 16U } },
        .ProxyCapacity      = 8ULL,
        .AssetCapacity      = 8ULL,
        .Readback           = { TestExtentSize * TestExtentSize * 4ULL },
        .Feature            = {},
        .PathTracingShaders = GetPathTracingShaders(),
    };
    StartOrReport( Renderer, Device, Desc );

    RenderTargetSamples( Renderer, 16ULL );
    Renderer.RequestStop();
    Renderer.Join();

    const auto Readback = Renderer.GetReadbackData();
    LUMEN_CHECK_HAS_VALUE( Readback );

    /**
     * INFO: Foreground center-bottom sits inside the overhead shadow beneath the sphere, while
     *       far-left and far-right floor pixels sit in direct sunlight.
     */
    /**
     * INFO: The readback rows follow the GL convention (row 0 is the bottom row), so the pixels
     *       below are the projection of the shadowed floor directly beneath the sphere; the same
     *       row far-left and far-right sits in direct sunlight.
     */
    /**
     * INFO: The readback rows follow the GL convention (row 0 is the bottom row). The sun is directly
     *       overhead, so the shadowed floor sits in the dark region beneath the sphere (rows ~25-40);
     *       the sphere also bounces indirect light there, so the assertion uses the darkest sample of a
     *       central patch rather than one hand-picked pixel.
     */
    Float32 ShadowLuma = 1.0F;
    for ( UInt32 Row = 25U; Row <= 40U; ++Row )
    {
        for ( UInt32 Col = 24U; Col <= 40U; Col += 2U )
        {
            ShadowLuma = Maths::Min( ShadowLuma, Luminance( ReadPixelRgb( *Readback, Col, Row ) ) );
        }
    }
    const Float32 LitLeft  = Luminance( ReadPixelRgb( *Readback, 6U, 45U ) );
    const Float32 LitRight = Luminance( ReadPixelRgb( *Readback, 58U, 45U ) );
    LUMEN_CHECK_TRUE( ShadowLuma < LitLeft * 0.5F );
    LUMEN_CHECK_TRUE( ShadowLuma < LitRight * 0.5F );
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, VarianceDecaysAcrossAccumulatedSamples )
{
    const FSimpleMeshData Floor = MakePlaneMesh( 12.0F );

    constexpr FRenderGeometryId FloorGeo{ 1ULL };
    constexpr FRenderMaterialId FloorMat{ 2ULL };
    constexpr FRenderProxyId CameraProxy{ 1ULL };
    constexpr FRenderProxyId FloorProxy{ 2ULL };

    const FRenderCameraRecord Camera{
        .ProxyId    = CameraProxy,
        .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ 0.0F, 2.0F, 0.0F }, Maths::FVec3f{ 0.0F, 0.0F, 0.01F },
                                               Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
        .Projection = Maths::FMat4x4f::Perspective( 60.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
        .Flags      = ERenderCameraFlags::Active,
    };
    const FRenderTransformRecord Transforms[] = {
        { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
        { .ProxyId = FloorProxy, .Flags = ERenderTransformFlags::Visible },
    };
    const FRenderMeshRecord Mesh{ .ProxyId        = FloorProxy,
                                  .GeometryId     = FloorGeo,
                                  .MaterialId     = FloorMat,
                                  .TransformIndex = 1ULL,
                                  .Flags          = ERenderMeshFlags::Visible };

    FRenderSnapshotStream Stream(
        { .TransformCapacity = 4ULL, .MeshCapacity = 4ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
    FSceneExtractor Extractor( Stream );
    LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                .FrameIndex = 1ULL,
                                                .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                .Meshes     = TSpan<const FRenderMeshRecord>{ &Mesh, 1ULL },
                                                .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

    FRenderEnvironment Env;
    Env.SunColor      = Maths::FVec3f{ 0.0F };
    Env.CloudCoverage = 0.6F;
    Env.Generation    = 1ULL;

    /**
     * INFO: The denoiser is off: this measures the Monte Carlo variance of the accumulated estimator itself,
     *       which a spatial filter would hide behind the image's own signal variance.
     */
    /**
     * INFO: Each measurement is a complete independent run stopped and joined before its readback
     *       is read. The readback span stays valid only until the next consumed frame reuses it,
     *       and the polling loop leaves duplicate requests queued behind the frame that reaches the
     *       target: reading the live span would race the render thread's next texture-to-buffer
     *       copy into it (the same hazard ForwardOpenGLTests documents). Pinning TargetSamples to
     *       the measured count freezes accumulation there, so the queued duplicates drained by Join
     *       only rewrite the same resolve.
     */
    const auto MeasureCenterVarianceAtSamples = [&] ( const UInt64 InTargetSamples ) -> Float32
    {
        const TSharedRef<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();

        FRenderer Renderer;
        LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = FloorGeo,
                                                            .Positions = { Floor.Positions.data(), Floor.Positions.size() },
                                                            .Normals   = { Floor.Normals.data(), Floor.Normals.size() },
                                                            .Indices   = { Floor.Indices.data(), Floor.Indices.size() } } ) );
        LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
            { .Id      = FloorMat,
              .Shaders = {},
              .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.85F }, .Roughness = 1.0F } } } ) );
        LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( Env ) );

        const FRendererDesc Desc{
            .SnapshotStream     = &Stream,
            .Extent             = { TestExtentSize, TestExtentSize, 1U },
            .NativeWindow       = {},
            .Backend            = ERendererBackend::OpenGL,
            .CommandCapacity    = 64ULL,
            .Shaders            = {},
            .Technique          = ERenderTechnique::PathTracing,
            .Settings           = { .PathTracing = { .MaxBounces    = 2U,
                                                     .TargetSamples = static_cast<UInt32>( InTargetSamples ),
                                                     .bDenoise      = false } },
            .ProxyCapacity      = 4ULL,
            .AssetCapacity      = 4ULL,
            .Readback           = { TestExtentSize * TestExtentSize * 4ULL },
            .Feature            = {},
            .PathTracingShaders = GetPathTracingShaders(),
        };
        StartOrReport( Renderer, Device, Desc );

        RenderTargetSamples( Renderer, InTargetSamples );
        Renderer.RequestStop();
        Renderer.Join();

        const auto Readback = Renderer.GetReadbackData();
        LUMEN_CHECK_HAS_VALUE( Readback );
        return ComputeCenterVariance( *Readback );
    };

    const Float32 VarianceAtOne  = MeasureCenterVarianceAtSamples( 1ULL );
    const Float32 VarianceAtMany = MeasureCenterVarianceAtSamples( 24ULL );
    LUMEN_CHECK_TRUE( VarianceAtOne > 0.0F );
    LUMEN_CHECK_TRUE( VarianceAtMany < VarianceAtOne * 0.25F );
}

/**
 * INFO: A floor lit by a cloudy sky, seen by a camera that glides over it. Losing the history on the way shows as the
 *       noise of a single sample: the mean of the image, which every other test measures, would not change.
 */

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, MovingCameraKeepsTheSamplesOfWhatItSees )
{
    const FSimpleMeshData Floor = MakePlaneMesh( 12.0F );

    constexpr FRenderGeometryId FloorGeo{ 1ULL };
    constexpr FRenderMaterialId FloorMat{ 2ULL };
    constexpr FRenderProxyId CameraProxy{ 1ULL };
    constexpr FRenderProxyId FloorProxy{ 2ULL };
    constexpr Float32 StepPerFrame = 0.003F;

    const FRenderTransformRecord Transforms[] = {
        { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
        { .ProxyId = FloorProxy, .Flags = ERenderTransformFlags::Visible },
    };
    const FRenderMeshRecord Mesh{ .ProxyId        = FloorProxy,
                                  .GeometryId     = FloorGeo,
                                  .MaterialId     = FloorMat,
                                  .TransformIndex = 1ULL,
                                  .Flags          = ERenderMeshFlags::Visible };

    const auto MeasureVarianceAfter = [&] ( const UInt64 InFrameCount ) -> Float32
    {
        FRenderSnapshotStream Stream(
            { .TransformCapacity = 4ULL, .MeshCapacity = 4ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
        FSceneExtractor Extractor( Stream );
        const auto PublishAt = [&] ( const UInt64 InFrame )
        {
            const Float32 Offset = StepPerFrame * static_cast<Float32>( InFrame );
            const FRenderCameraRecord Camera{
                .ProxyId    = CameraProxy,
                .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ Offset, 2.0F, 0.0F }, Maths::FVec3f{ Offset, 0.0F, 0.01F },
                                                       Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
                .Projection = Maths::FMat4x4f::Perspective( 60.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
                .Flags      = ERenderCameraFlags::Active,
            };
            LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                        .FrameIndex = InFrame,
                                                        .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                        .Meshes     = TSpan<const FRenderMeshRecord>{ &Mesh, 1ULL },
                                                        .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );
        };
        PublishAt( 1ULL );

        const TSharedRef<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();
        FRenderer Renderer;
        LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = FloorGeo,
                                                            .Positions = { Floor.Positions.data(), Floor.Positions.size() },
                                                            .Normals   = { Floor.Normals.data(), Floor.Normals.size() },
                                                            .Indices   = { Floor.Indices.data(), Floor.Indices.size() } } ) );
        LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
            { .Id      = FloorMat,
              .Shaders = {},
              .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.85F }, .Roughness = 1.0F } } } ) );
        FRenderEnvironment Env;
        Env.SunColor      = Maths::FVec3f{ 0.0F };
        Env.CloudCoverage = 0.6F;
        Env.Generation    = 1ULL;
        LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( Env ) );

        FRendererDesc Desc;
        Desc.SnapshotStream       = &Stream;
        Desc.Extent               = { TestExtentSize, TestExtentSize, 1U };
        Desc.Backend              = ERendererBackend::OpenGL;
        Desc.CommandCapacity      = 64ULL;
        Desc.Technique            = ERenderTechnique::PathTracing;
        Desc.Settings.PathTracing = { .MaxBounces = 2U, .TargetSamples = 0U, .bDenoise = false };
        Desc.ProxyCapacity        = 4ULL;
        Desc.AssetCapacity        = 4ULL;
        Desc.Readback             = { TestExtentSize * TestExtentSize * 4ULL };
        Desc.PathTracingShaders   = GetPathTracingShaders();
        StartOrReport( Renderer, Device, Desc );

        /**
         * INFO: Each frame is requested once, while the GPU still draws the one before: the render thread has to keep the
         *       request, and to end the last frame, with nothing else to wake it up. A repeated request would also
         *       render the last view twice, and let a still camera hide what the moving one lost.
         */
        const Float64 Deadline = HAL::FPlatformTime::Seconds() + SampleWaitTimeoutSeconds;
        UInt64 Requested       = 0ULL;
        Bool bDone             = false;
        while ( not bDone and HAL::FPlatformTime::Seconds() < Deadline )
        {
            Renderer.SwapStatusBuffers();
            const FRenderFrameStatus &Status = Renderer.GetStatus();
            if ( Status.LastConsumedFrame >= Requested and Requested < InFrameCount )
            {
                ++Requested;
                PublishAt( Requested );
                LUMEN_CHECK_HAS_VALUE( Renderer.RequestRender( Requested ) );
            }
            bDone = Status.LastConsumedFrame >= InFrameCount and Status.LastCompletedTimeline == Status.LastSubmittedTimeline;
            HAL::FPlatformTime::Sleep( 0.0005 );
        }
        LUMEN_CHECK_MSG( bDone, "A frame was lost, or never ended, without a second request." );
        Renderer.RequestStop();
        Renderer.Join();

        const auto Readback = Renderer.GetReadbackData();
        LUMEN_CHECK_HAS_VALUE( Readback );
        return Readback ? ComputeCenterVariance( *Readback ) : 0.0F;
    };

    const Float32 VarianceAtOne  = MeasureVarianceAfter( 1ULL );
    const Float32 VarianceInMove = MeasureVarianceAfter( 97ULL );
    LUMEN_CHECK_TRUE( VarianceAtOne > 0.0F );
    LUMEN_CHECK_TRUE( VarianceInMove < VarianceAtOne * 0.25F );
}

namespace
{

    /**
     * @struct FSettingsRun
     * @brief One session showing a sun-lit floor with a sphere on it and a lamp above, whose settings change on the way.
     */
    struct FSettingsRun final
    {
        FRenderSettings Start;             /**< Settings the session starts with. */
        TOptional<FRenderSettings> Live{}; /**< Settings requested once the image reached its target. */
        Bool bMoveCamera    = false;       /**< Moves the camera a little once the target is reached, after Live. */
        UInt64 SampleCount  = 0ULL;        /**< Samples of the image when the session ended. */
        UInt64 TracedFrames = 0ULL;        /**< Frames rendered until the first target was reached. */

        /** @brief Renders until the image reached its target again after each change, and returns the last one. */
        [[nodiscard]] TVector<Byte> Render ();
    };

    TVector<Byte> FSettingsRun::Render ()
    {
        const TSharedRef<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();
        const FSimpleMeshData Floor              = MakePlaneMesh( 10.0F );
        const FSimpleMeshData Sphere             = MakeSphereMesh( 0.5F );

        const FRenderTransformRecord Transforms[] = {
            { .ProxyId = FRenderProxyId{ 1ULL }, .Flags = ERenderTransformFlags::Visible },
            { .ProxyId = FRenderProxyId{ 2ULL }, .Flags = ERenderTransformFlags::Visible },
            { .ProxyId        = FRenderProxyId{ 3ULL },
              .WorldTransform = Maths::FMat4x4f::Translate( Maths::FVec3f{ -0.4F, 0.5F, 0.0F } ),
              .Flags          = ERenderTransformFlags::Visible },
            { .ProxyId        = FRenderProxyId{ 4ULL },
              .WorldTransform = Maths::FMat4x4f::Translate( Maths::FVec3f{ 1.4F, 1.6F, 0.0F } ),
              .Flags          = ERenderTransformFlags::Visible },
        };
        TVector<FRenderMeshRecord> Meshes;
        for ( UInt64 Index = 1ULL; Index < 4ULL; ++Index )
        {
            Meshes.push_back( { .ProxyId        = FRenderProxyId{ Index + 1ULL },
                                .GeometryId     = FRenderGeometryId{ Index == 1ULL ? 1ULL : 2ULL },
                                .MaterialId     = FRenderMaterialId{ Index == 3ULL ? 2ULL : 1ULL },
                                .TransformIndex = Index,
                                .Flags          = ERenderMeshFlags::Visible } );
        }

        FRenderSnapshotStream Stream(
            { .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
        FSceneExtractor Extractor( Stream );
        const auto PublishFrom = [&] ( const UInt64 InFrame, const Float32 InOffset )
        {
            const FRenderCameraRecord Camera{
                .ProxyId    = FRenderProxyId{ 1ULL },
                .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ InOffset, 2.0F, 3.6F }, Maths::FVec3f{ 0.0F, 0.3F, 0.0F },
                                                       Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
                .Projection = Maths::FMat4x4f::Perspective( 45.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
                .Flags      = ERenderCameraFlags::Active,
            };
            LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                        .FrameIndex = InFrame,
                                                        .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                        .Meshes  = TSpan<const FRenderMeshRecord>{ Meshes.data(), Meshes.size() },
                                                        .Cameras = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );
        };
        PublishFrom( 1ULL, 0.0F );

        FRenderer Renderer;
        for ( const auto &[Id, Mesh] : { TPair<UInt64, const FSimpleMeshData &>{ 1ULL, Floor }, { 2ULL, Sphere } } )
        {
            LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = FRenderGeometryId{ Id },
                                                                .Positions = { Mesh.Positions.data(), Mesh.Positions.size() },
                                                                .Normals   = { Mesh.Normals.data(), Mesh.Normals.size() },
                                                                .Indices   = { Mesh.Indices.data(), Mesh.Indices.size() } } ) );
        }
        LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
            { .Id      = FRenderMaterialId{ 1ULL },
              .Shaders = {},
              .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.7F }, .Roughness = 1.0F } } } ) );
        LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
            { .Id      = FRenderMaterialId{ 2ULL },
              .Shaders = {},
              .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{
                  .BaseColor = Maths::FVec3f{ 0.0F }, .Emission = Maths::FVec3f{ 1.0F }, .EmissionStrength = 2.0F } } } ) );

        FRenderEnvironment Env;
        Env.SunDirection  = Maths::FVec3f{ -0.4F, 0.8F, 0.3F };
        Env.SunColor      = Maths::FVec3f{ 0.8F };
        Env.CloudCoverage = 0.0F;
        Env.Generation    = 1ULL;
        LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( Env ) );
        FRendererInternalAccess::SetUniformSkyOverrideForTest( Renderer, TOptional<Maths::FVec3f>{ Maths::FVec3f{ 0.02F } } );

        FRendererDesc Desc;
        Desc.SnapshotStream     = &Stream;
        Desc.Extent             = { TestExtentSize, TestExtentSize, 1U };
        Desc.Backend            = ERendererBackend::OpenGL;
        Desc.CommandCapacity    = 64ULL;
        Desc.Technique          = ERenderTechnique::PathTracing;
        Desc.Settings           = Start;
        Desc.ProxyCapacity      = 8ULL;
        Desc.AssetCapacity      = 8ULL;
        Desc.Readback           = { TestExtentSize * TestExtentSize * 4ULL };
        Desc.PathTracingShaders = GetPathTracingShaders();
        StartOrReport( Renderer, Device, Desc );

        /**
         * INFO: The tracing stops at the target, so the frames rendered past it change nothing. They are what tells a change
         *       that was taken into account from one still waiting for the next frame.
         */
        UInt64 Frame              = 1ULL;
        const auto RenderToTarget = [&] ( const FPathTracingDesc &InSettings )
        {
            const UInt64 InTarget        = InSettings.TargetSamples;
            const UInt64 FramesPerSample = InSettings.bInterleave ? PathTracing::SlotCount : 1ULL;
            Renderer.SwapStatusBuffers();
            const UInt64 LastWanted = Renderer.GetStatus().RenderedFrameCount + FramesPerSample * InTarget + 8ULL;
            const Float64 Deadline  = HAL::FPlatformTime::Seconds() + SampleWaitTimeoutSeconds;
            while ( HAL::FPlatformTime::Seconds() < Deadline )
            {
                static_cast<void>( Renderer.RequestRender( Frame ) );
                Renderer.SwapStatusBuffers();
                const FRenderFrameStatus &Status = Renderer.GetStatus();
                if ( TracedFrames == 0ULL and Status.ExtensionFrameCount >= InTarget )
                {
                    TracedFrames = Status.RenderedFrameCount;
                }
                if ( Status.LastConsumedFrame >= Frame )
                {
                    ++Frame;
                }
                if ( Status.RenderedFrameCount >= LastWanted and Status.ExtensionFrameCount >= InTarget )
                {
                    SampleCount = Status.ExtensionFrameCount;
                    return;
                }
                HAL::FPlatformTime::Sleep( 0.0005 );
            }
            LUMEN_CHECK_MSG( false, "The image did not reach its target in time." );
        };
        RenderToTarget( Start.PathTracing );
        if ( Live )
        {
            LUMEN_CHECK_HAS_VALUE( Renderer.RequestSettings( *Live ) );
            RenderToTarget( Live->PathTracing );
        }
        if ( bMoveCamera )
        {
            PublishFrom( 2ULL, 0.1F );
            RenderToTarget( Live ? Live->PathTracing : Start.PathTracing );
        }

        LUMEN_CHECK_TRUE( Renderer.DrainAssetFailures().empty() );
        Renderer.RequestStop();
        Renderer.Join();
        const auto Readback = Renderer.GetReadbackData();
        LUMEN_CHECK_HAS_VALUE( Readback );
        return { Readback->begin(), Readback->end() };
    }

    /** @brief Mean displayed luminance of an image. */
    [[nodiscard]] Float32 ComputeMeanLuminance ( const TVector<Byte> &InImage ) noexcept
    {
        Float32 Sum = 0.0F;
        for ( UInt32 Pixel = 0U; Pixel < TestExtentSize * TestExtentSize; ++Pixel )
        {
            Sum +=
                Luminance( ReadPixelRgb( { InImage.data(), InImage.size() }, Pixel % TestExtentSize, Pixel / TestExtentSize ) );
        }
        return Sum / static_cast<Float32>( TestExtentSize * TestExtentSize );
    }

    /** @brief Mean difference between the displayed luminance of the same pixel in two images. */
    [[nodiscard]] Float32 ComputeMeanDifference ( const TVector<Byte> &InImageA, const TVector<Byte> &InImageB ) noexcept
    {
        Float32 Sum = 0.0F;
        for ( UInt32 Pixel = 0U; Pixel < TestExtentSize * TestExtentSize; ++Pixel )
        {
            const UInt32 Column = Pixel % TestExtentSize;
            const UInt32 Row    = Pixel / TestExtentSize;
            Sum += Maths::Abs( Luminance( ReadPixelRgb( { InImageA.data(), InImageA.size() }, Column, Row ) ) -
                               Luminance( ReadPixelRgb( { InImageB.data(), InImageB.size() }, Column, Row ) ) );
        }
        return Sum / static_cast<Float32>( TestExtentSize * TestExtentSize );
    }

} // namespace

LUMEN_INTEGRATION_TEST( FRenderSettings_OpenGL, LightSamplingChangesTheNoiseAndNotTheImage )
{
    constexpr UInt32 SampleTarget = 128U;
    const auto RenderWith         = [] ( const FPathTracingLightSettings &InLight ) -> TVector<Byte>
    {
        return FSettingsRun{ .Start = { .PathTracing = { .MaxBounces    = 2U,
                                                         .TargetSamples = SampleTarget,
                                                         .bDenoise      = false,
                                                         .bInterleave   = false,
                                                         .Light         = InLight } } }
            .Render();
    };
    const TVector<Byte> Reference = RenderWith( {} );
    const Float32 Expected        = ComputeMeanLuminance( Reference );
    LUMEN_CHECK_TRUE( Expected > 0.1F and Expected < 0.9F );
    for ( const FPathTracingLightSettings &Light : { FPathTracingLightSettings{ .SunShare = 0.2F, .Candidates = 16U },
                                                     FPathTracingLightSettings{ .SunShare = 0.85F, .Candidates = 1U } } )
    {
        const TVector<Byte> Image = RenderWith( Light );
        LUMEN_CHECK_TRUE( Image != Reference );
        LUMEN_CHECK_TRUE( Maths::Abs( ComputeMeanLuminance( Image ) - Expected ) < 0.005F );
        LUMEN_CHECK_TRUE( ComputeMeanDifference( Image, Reference ) < 0.02F );
    }
}

LUMEN_INTEGRATION_TEST( FRenderSettings_OpenGL, TracingEveryPixelEachFrameShowsTheSameImageSooner )
{
    for ( const Bool bDenoise : { false, true } )
    {
        FSettingsRun Interleaved{ .Start = { .PathTracing = { .MaxBounces = 2U, .TargetSamples = 48U, .bDenoise = bDenoise } },
                                  .bMoveCamera = true };
        FSettingsRun EveryPixel                  = Interleaved;
        EveryPixel.Start.PathTracing.bInterleave = false;

        const TVector<Byte> Expected = Interleaved.Render();
        const TVector<Byte> Image    = EveryPixel.Render();
        LUMEN_CHECK_EQ( EveryPixel.SampleCount, 48ULL );
        LUMEN_CHECK_TRUE( EveryPixel.TracedFrames * 3ULL < Interleaved.TracedFrames );
        LUMEN_CHECK_TRUE( Maths::Abs( ComputeMeanLuminance( Image ) - ComputeMeanLuminance( Expected ) ) < 0.005F );
        LUMEN_CHECK_TRUE( ComputeMeanDifference( Image, Expected ) < 0.02F );
    }
}

LUMEN_INTEGRATION_TEST( FRenderSettings_OpenGL, SettingsChangedLiveGiveTheImageOfASessionStartedWithThem )
{
    constexpr FRenderSettings Base{ .PathTracing = { .MaxBounces = 2U, .TargetSamples = 32U } };
    const TVector<Byte> Before = FSettingsRun{ .Start = Base }.Render();

    /**
     * INFO: The exposure applies to the finished image: not a sample is traced again, and not a byte differs.
     */
    FRenderSettings Exposed  = Base;
    Exposed.Image.Exposure   = 2.0F;
    const TVector<Byte> Live = FSettingsRun{ .Start = Base, .Live = TOptional<FRenderSettings>{ Exposed } }.Render();
    LUMEN_CHECK_TRUE( Live == FSettingsRun{ .Start = Exposed }.Render() );
    LUMEN_CHECK_TRUE( ComputeMeanLuminance( Live ) > ComputeMeanLuminance( Before ) + 0.05F );

    /**
     * INFO: These trace new samples: the images agree without being the same.
     */
    FRenderSettings Smaller              = Base;
    Smaller.Image.RenderScale            = 0.5F;
    FRenderSettings Unfiltered           = Base;
    Unfiltered.PathTracing.bDenoise      = false;
    FRenderSettings Narrow               = Base;
    Narrow.PathTracing.Denoise.PassCount = 2U;
    for ( const FRenderSettings &Settings : { Smaller, Unfiltered, Narrow } )
    {
        const TVector<Byte> Changed = FSettingsRun{ .Start = Base, .Live = TOptional<FRenderSettings>{ Settings } }.Render();
        const TVector<Byte> Started = FSettingsRun{ .Start = Settings }.Render();
        LUMEN_CHECK_TRUE( Changed != Before );
        LUMEN_CHECK_TRUE( ComputeMeanDifference( Changed, Started ) < 0.02F );
        LUMEN_CHECK_TRUE( Maths::Abs( ComputeMeanLuminance( Changed ) - ComputeMeanLuminance( Started ) ) < 0.005F );
    }
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, WhiteFurnaceConvergesToUniformSky )
{
    const TSharedRef<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();
    const FSimpleMeshData Floor              = MakePlaneMesh( 12.0F );

    constexpr FRenderGeometryId FloorGeo{ 1ULL };
    constexpr FRenderMaterialId WhiteMat{ 2ULL };
    constexpr FRenderProxyId CameraProxy{ 1ULL };
    constexpr FRenderProxyId FloorProxy{ 2ULL };

    const FRenderCameraRecord Camera{
        .ProxyId    = CameraProxy,
        .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ 0.0F, 3.0F, 0.0F }, Maths::FVec3f{ 0.0F, 0.0F, 0.01F },
                                               Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
        .Projection = Maths::FMat4x4f::Perspective( 60.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
        .Flags      = ERenderCameraFlags::Active,
    };
    const FRenderTransformRecord Transforms[] = {
        { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
        { .ProxyId = FloorProxy, .Flags = ERenderTransformFlags::Visible },
    };
    const FRenderMeshRecord Mesh{ .ProxyId        = FloorProxy,
                                  .GeometryId     = FloorGeo,
                                  .MaterialId     = WhiteMat,
                                  .TransformIndex = 1ULL,
                                  .Flags          = ERenderMeshFlags::Visible };

    FRenderSnapshotStream Stream(
        { .TransformCapacity = 4ULL, .MeshCapacity = 4ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
    FSceneExtractor Extractor( Stream );
    LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                .FrameIndex = 1ULL,
                                                .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                .Meshes     = TSpan<const FRenderMeshRecord>{ &Mesh, 1ULL },
                                                .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

    FRenderer Renderer;
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = FloorGeo,
                                                        .Positions = { Floor.Positions.data(), Floor.Positions.size() },
                                                        .Normals   = { Floor.Normals.data(), Floor.Normals.size() },
                                                        .Indices   = { Floor.Indices.data(), Floor.Indices.size() } } ) );
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
        { .Id      = WhiteMat,
          .Shaders = {},
          .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 1.0F }, .Roughness = 1.0F } } } ) );

    constexpr Maths::FVec3f UniformSky{ 0.5F, 0.5F, 0.5F };
    FRenderEnvironment Env;
    Env.SunColor      = Maths::FVec3f{ 0.0F };
    Env.CloudCoverage = 0.0F;
    Env.Generation    = 1ULL;
    LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( Env ) );
    FRendererInternalAccess::SetUniformSkyOverrideForTest( Renderer, TOptional<Maths::FVec3f>{ UniformSky } );

    const FRendererDesc Desc{
        .SnapshotStream     = &Stream,
        .Extent             = { TestExtentSize, TestExtentSize, 1U },
        .NativeWindow       = {},
        .Backend            = ERendererBackend::OpenGL,
        .CommandCapacity    = 64ULL,
        .Shaders            = {},
        .Technique          = ERenderTechnique::PathTracing,
        .Settings           = { .PathTracing = { .MaxBounces = 4U, .TargetSamples = 16U } },
        .ProxyCapacity      = 4ULL,
        .AssetCapacity      = 4ULL,
        .Readback           = { TestExtentSize * TestExtentSize * 4ULL },
        .Feature            = {},
        .PathTracingShaders = GetPathTracingShaders(),
    };
    StartOrReport( Renderer, Device, Desc );

    RenderTargetSamples( Renderer, 16ULL );
    Renderer.RequestStop();
    Renderer.Join();

    const auto Readback = Renderer.GetReadbackData();
    LUMEN_CHECK_HAS_VALUE( Readback );

    const Maths::FVec3f Center   = ReadPixelRgb( *Readback, 32U, 32U );
    const Maths::FVec3f Expected = ExpectedDisplayColor( UniformSky );
    LUMEN_CHECK( Maths::IsEqual( Center.X, Expected.X, 0.05F ) );
    LUMEN_CHECK( Maths::IsEqual( Center.Y, Expected.Y, 0.05F ) );
    LUMEN_CHECK( Maths::IsEqual( Center.Z, Expected.Z, 0.05F ) );
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, AnalyticLambertMatchesSunIrradiance )
{
    const TSharedRef<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();
    const FSimpleMeshData Floor              = MakePlaneMesh( 12.0F );

    constexpr FRenderGeometryId FloorGeo{ 1ULL };
    constexpr FRenderMaterialId LambertMat{ 2ULL };
    constexpr FRenderProxyId CameraProxy{ 1ULL };
    constexpr FRenderProxyId FloorProxy{ 2ULL };

    const FRenderCameraRecord Camera{
        .ProxyId    = CameraProxy,
        .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ 0.0F, 3.0F, 0.0F }, Maths::FVec3f{ 0.0F, 0.0F, 0.01F },
                                               Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
        .Projection = Maths::FMat4x4f::Perspective( 60.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
        .Flags      = ERenderCameraFlags::Active,
    };
    const FRenderTransformRecord Transforms[] = {
        { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
        { .ProxyId = FloorProxy, .Flags = ERenderTransformFlags::Visible },
    };
    const FRenderMeshRecord Mesh{ .ProxyId        = FloorProxy,
                                  .GeometryId     = FloorGeo,
                                  .MaterialId     = LambertMat,
                                  .TransformIndex = 1ULL,
                                  .Flags          = ERenderMeshFlags::Visible };

    FRenderSnapshotStream Stream(
        { .TransformCapacity = 4ULL, .MeshCapacity = 4ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
    FSceneExtractor Extractor( Stream );
    LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                .FrameIndex = 1ULL,
                                                .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                .Meshes     = TSpan<const FRenderMeshRecord>{ &Mesh, 1ULL },
                                                .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

    constexpr Maths::FVec3f Albedo{ 0.6F, 0.4F, 0.2F };
    constexpr Maths::FVec3f SunIrradiance{ 2.0F, 2.0F, 2.0F };

    FRenderer Renderer;
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = FloorGeo,
                                                        .Positions = { Floor.Positions.data(), Floor.Positions.size() },
                                                        .Normals   = { Floor.Normals.data(), Floor.Normals.size() },
                                                        .Indices   = { Floor.Indices.data(), Floor.Indices.size() } } ) );
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
        { .Id      = LambertMat,
          .Shaders = {},
          .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Albedo, .Roughness = 1.0F } } } ) );

    FRenderEnvironment Env;
    Env.SunDirection  = Maths::FVec3f{ 0.0F, 1.0F, 0.0F };
    Env.SunColor      = SunIrradiance;
    Env.CloudCoverage = 0.0F;
    Env.Generation    = 1ULL;
    LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( Env ) );
    FRendererInternalAccess::SetUniformSkyOverrideForTest( Renderer, TOptional<Maths::FVec3f>{ Maths::FVec3f{ 0.0F } } );

    const FRendererDesc Desc{
        .SnapshotStream     = &Stream,
        .Extent             = { TestExtentSize, TestExtentSize, 1U },
        .NativeWindow       = {},
        .Backend            = ERendererBackend::OpenGL,
        .CommandCapacity    = 64ULL,
        .Shaders            = {},
        .Technique          = ERenderTechnique::PathTracing,
        .Settings           = { .PathTracing = { .MaxBounces = 4U, .TargetSamples = 16U } },
        .ProxyCapacity      = 4ULL,
        .AssetCapacity      = 4ULL,
        .Readback           = { TestExtentSize * TestExtentSize * 4ULL },
        .Feature            = {},
        .PathTracingShaders = GetPathTracingShaders(),
    };
    StartOrReport( Renderer, Device, Desc );

    RenderTargetSamples( Renderer, 16ULL );
    Renderer.RequestStop();
    Renderer.Join();

    const auto Readback = Renderer.GetReadbackData();
    LUMEN_CHECK_HAS_VALUE( Readback );

    const Maths::FVec3f LinearExpected = ( Albedo * SunIrradiance ) * ( 1.0F / Maths::Pi<Float32> );
    const Maths::FVec3f Expected       = ExpectedDisplayColor( LinearExpected );
    const Maths::FVec3f Center         = ReadPixelRgb( *Readback, 32U, 32U );
    LUMEN_CHECK( Maths::IsEqual( Center.X, Expected.X, 0.04F ) );
    LUMEN_CHECK( Maths::IsEqual( Center.Y, Expected.Y, 0.04F ) );
    LUMEN_CHECK( Maths::IsEqual( Center.Z, Expected.Z, 0.04F ) );
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, MirrorSphereReflectsSunDisc )
{
    const TSharedRef<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();
    const FSimpleMeshData Sphere             = MakeSphereMesh( 1.0F, 32U, 16U );

    constexpr FRenderGeometryId SphereGeo{ 1ULL };
    constexpr FRenderMaterialId MirrorMat{ 2ULL };
    constexpr FRenderProxyId CameraProxy{ 1ULL };
    constexpr FRenderProxyId SphereProxy{ 2ULL };

    const FRenderCameraRecord Camera{
        .ProxyId    = CameraProxy,
        .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ 0.0F, 0.0F, 3.0F }, Maths::FVec3f{ 0.0F, 0.0F, 0.0F },
                                               Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
        .Projection = Maths::FMat4x4f::Perspective( 55.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
        .Flags      = ERenderCameraFlags::Active,
    };
    const FRenderTransformRecord Transforms[] = {
        { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
        { .ProxyId = SphereProxy, .Flags = ERenderTransformFlags::Visible },
    };
    const FRenderMeshRecord Mesh{ .ProxyId        = SphereProxy,
                                  .GeometryId     = SphereGeo,
                                  .MaterialId     = MirrorMat,
                                  .TransformIndex = 1ULL,
                                  .Flags          = ERenderMeshFlags::Visible };

    FRenderSnapshotStream Stream(
        { .TransformCapacity = 4ULL, .MeshCapacity = 4ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
    FSceneExtractor Extractor( Stream );
    LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                .FrameIndex = 1ULL,
                                                .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                .Meshes     = TSpan<const FRenderMeshRecord>{ &Mesh, 1ULL },
                                                .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

    FRenderer Renderer;
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = SphereGeo,
                                                        .Positions = { Sphere.Positions.data(), Sphere.Positions.size() },
                                                        .Normals   = { Sphere.Normals.data(), Sphere.Normals.size() },
                                                        .Indices   = { Sphere.Indices.data(), Sphere.Indices.size() } } ) );
    LUMEN_CHECK_HAS_VALUE(
        Renderer.RegisterMaterial( { .Id      = MirrorMat,
                                     .Shaders = {},
                                     .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{
                                         .BaseColor = Maths::FVec3f{ 1.0F }, .Metallic = 1.0F, .Roughness = 0.0F } } } ) );

    FRenderEnvironment Env;
    Env.SunDirection        = Maths::FVec3f{ 0.0F, 0.0F, 1.0F };
    Env.SunCosAngularRadius = 0.99F;
    Env.SunColor            = Maths::FVec3f{ 5.0F, 5.0F, 5.0F };
    Env.CloudCoverage       = 0.0F;
    Env.Generation          = 1ULL;
    LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( Env ) );
    FRendererInternalAccess::SetUniformSkyOverrideForTest( Renderer, TOptional<Maths::FVec3f>{ Maths::FVec3f{ 0.0F } } );

    const FRendererDesc Desc{
        .SnapshotStream     = &Stream,
        .Extent             = { TestExtentSize, TestExtentSize, 1U },
        .NativeWindow       = {},
        .Backend            = ERendererBackend::OpenGL,
        .CommandCapacity    = 64ULL,
        .Shaders            = {},
        .Technique          = ERenderTechnique::PathTracing,
        .Settings           = { .PathTracing = { .MaxBounces = 4U, .TargetSamples = 8U } },
        .ProxyCapacity      = 4ULL,
        .AssetCapacity      = 4ULL,
        .Readback           = { TestExtentSize * TestExtentSize * 4ULL },
        .Feature            = {},
        .PathTracingShaders = GetPathTracingShaders(),
    };
    StartOrReport( Renderer, Device, Desc );

    RenderTargetSamples( Renderer, 8ULL );
    Renderer.RequestStop();
    Renderer.Join();

    const auto Readback = Renderer.GetReadbackData();
    LUMEN_CHECK_HAS_VALUE( Readback );

    const Maths::FVec3f Center = ReadPixelRgb( *Readback, 32U, 32U );
    const Maths::FVec3f Corner = ReadPixelRgb( *Readback, 2U, 2U );
    LUMEN_CHECK_TRUE( Luminance( Center ) > 0.7F );
    LUMEN_CHECK_TRUE( Luminance( Corner ) < 0.02F );
}

LUMEN_INTEGRATION_TEST( FPathTracing_OpenGL, DegenerateTriangleProducesNoNaNOrCrash )
{
    const TSharedRef<RHI::IRHIDevice> Device = CreateOpenGLTestDevice();

    constexpr FRenderGeometryId MeshGeo{ 1ULL };
    constexpr FRenderMaterialId MeshMat{ 2ULL };
    constexpr FRenderProxyId CameraProxy{ 1ULL };
    constexpr FRenderProxyId MeshProxy{ 2ULL };

    /**
     * INFO: Combines valid background geometry, a zero-area collinear needle and a tiny sliver whose
     *       Möller-Trumbore determinant falls below the shader determinant floor.
     */
    const TArray<Maths::FVec3f, 8U> Positions{
        Maths::FVec3f{ -4.0F, -4.0F, -2.0F }, Maths::FVec3f{ 4.0F, -4.0F, -2.0F },  Maths::FVec3f{ 4.0F, 4.0F, -2.0F },
        Maths::FVec3f{ -4.0F, 4.0F, -2.0F },  Maths::FVec3f{ 0.0F, 0.0F, 0.0F },    Maths::FVec3f{ 1.0F, 0.0F, 0.0F },
        Maths::FVec3f{ 2.0F, 0.0F, 0.0F },    Maths::FVec3f{ 0.0F, 1.0e-8F, 0.0F },
    };
    const TArray<UInt32, 12U> Indices{
        0U, 1U, 2U, 0U, 2U, 3U, 4U, 5U, 6U, 4U, 5U, 7U,
    };

    const FRenderCameraRecord Camera{
        .ProxyId    = CameraProxy,
        .View       = Maths::FMat4x4f::LookAt( Maths::FVec3f{ 0.0F, 0.0F, 4.0F }, Maths::FVec3f{ 0.0F, 0.0F, 0.0F },
                                               Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
        .Projection = Maths::FMat4x4f::Perspective( 55.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
        .Flags      = ERenderCameraFlags::Active,
    };
    const FRenderTransformRecord Transforms[] = {
        { .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
        { .ProxyId = MeshProxy, .Flags = ERenderTransformFlags::Visible },
    };
    const FRenderMeshRecord Mesh{ .ProxyId        = MeshProxy,
                                  .GeometryId     = MeshGeo,
                                  .MaterialId     = MeshMat,
                                  .TransformIndex = 1ULL,
                                  .Flags          = ERenderMeshFlags::Visible };

    FRenderSnapshotStream Stream(
        { .TransformCapacity = 4ULL, .MeshCapacity = 4ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
    FSceneExtractor Extractor( Stream );
    LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                .FrameIndex = 1ULL,
                                                .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                .Meshes     = TSpan<const FRenderMeshRecord>{ &Mesh, 1ULL },
                                                .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

    FRenderer Renderer;
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry(
        { .Id = MeshGeo, .Positions = { Positions.data(), Positions.size() }, .Indices = { Indices.data(), Indices.size() } } ) );
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
        { .Id      = MeshMat,
          .Shaders = {},
          .Surface =
              TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.6F, 0.8F, 0.6F }, .Roughness = 0.8F } } } ) );

    const FRendererDesc Desc{
        .SnapshotStream     = &Stream,
        .Extent             = { TestExtentSize, TestExtentSize, 1U },
        .NativeWindow       = {},
        .Backend            = ERendererBackend::OpenGL,
        .CommandCapacity    = 64ULL,
        .Shaders            = {},
        .Technique          = ERenderTechnique::PathTracing,
        .Settings           = { .PathTracing = { .MaxBounces = 4U, .TargetSamples = 4U } },
        .ProxyCapacity      = 4ULL,
        .AssetCapacity      = 4ULL,
        .Readback           = { TestExtentSize * TestExtentSize * 4ULL },
        .Feature            = {},
        .PathTracingShaders = GetPathTracingShaders(),
    };
    StartOrReport( Renderer, Device, Desc );

    RenderTargetSamples( Renderer, 4ULL );
    Renderer.RequestStop();
    Renderer.Join();

    const auto Readback = Renderer.GetReadbackData();
    LUMEN_CHECK_HAS_VALUE( Readback );
    LUMEN_CHECK_EQ( Readback->size(), static_cast<USize>( TestExtentSize ) * TestExtentSize * 4ULL );

    const Maths::FVec3f Center = ReadPixelRgb( *Readback, 32U, 32U );
    LUMEN_CHECK_TRUE( Luminance( Center ) > 0.05F );
}

LUMEN_INTEGRATION_TEST( FTechniqueSwitch_OpenGL, RasterToPathTracingReplacesFlatForwardColorWithLighting )
{
    const TVector<Byte> Readback = RunOpenGLTechniqueSwitch( ERenderTechnique::Raster, ERenderTechnique::PathTracing );
    LUMEN_CHECK_EQ( Readback.size(), static_cast<USize>( TestExtentSize ) * TestExtentSize * 4ULL );
    if ( Readback.size() != static_cast<USize>( TestExtentSize ) * TestExtentSize * 4ULL )
    {
        return;
    }

    /**
     * INFO: The forward program paints the white floor at exactly (1,1,1); the lit, tonemapped path traced
     *       floor is bright but never that saturated, which tells the two techniques apart on real pixels.
     */
    const Maths::FVec3f Center = ReadPixelRgb( { Readback.data(), Readback.size() }, TestExtentSize / 2U, TestExtentSize / 2U );
    LUMEN_CHECK_TRUE( Luminance( Center ) > 0.02F );
    LUMEN_CHECK_TRUE( Maths::Min( Center.X, Maths::Min( Center.Y, Center.Z ) ) < 0.995F );
}

LUMEN_INTEGRATION_TEST( FTechniqueSwitch_OpenGL, PathTracingToRasterRestoresTheForwardPass )
{
    const TVector<Byte> Readback = RunOpenGLTechniqueSwitch( ERenderTechnique::PathTracing, ERenderTechnique::Raster );
    LUMEN_CHECK_EQ( Readback.size(), static_cast<USize>( TestExtentSize ) * TestExtentSize * 4ULL );
    if ( Readback.size() != static_cast<USize>( TestExtentSize ) * TestExtentSize * 4ULL )
    {
        return;
    }

    const Maths::FVec3f Center = ReadPixelRgb( { Readback.data(), Readback.size() }, TestExtentSize / 2U, TestExtentSize / 2U );
    LUMEN_CHECK_TRUE( Maths::Min( Center.X, Maths::Min( Center.Y, Center.Z ) ) > 0.995F );
}

LUMEN_INTEGRATION_TEST( FPostFeature_PathTracing_OpenGL, PostFeatureLeavesTheAccumulationAndTheUncoveredPixelsUntouched )
{
    const FPostFeaturePathTracingRun Reference = RunPathTracingUnderPostFeature( false );
    const FPostFeaturePathTracingRun Covered   = RunPathTracingUnderPostFeature( true );

    constexpr USize ByteCount = static_cast<USize>( TestExtentSize ) * TestExtentSize * 4ULL;
    LUMEN_CHECK_EQ( Reference.Readback.size(), ByteCount );
    LUMEN_CHECK_EQ( Covered.Readback.size(), ByteCount );
    if ( Reference.Readback.size() != ByteCount or Covered.Readback.size() != ByteCount )
    {
        return;
    }
    LUMEN_CHECK_TRUE( Covered.PostRecordCount > 0ULL );
    LUMEN_CHECK_EQ( Covered.SampleCount, Reference.SampleCount );

    /**
     * INFO: The post feature draws onto the resolved target only: the right half must match the reference run
     *       exactly (same accumulation, same resolve), and the left half must lose green under the half-covering red.
     */
    USize DifferingRightPixels = 0ULL;
    Float32 LeftGreenLoss      = 0.0F;
    for ( UInt32 Y = 0U; Y < TestExtentSize; ++Y )
    {
        for ( UInt32 X = 0U; X < TestExtentSize; ++X )
        {
            const USize Offset = ( static_cast<USize>( Y ) * TestExtentSize + X ) * 4ULL;
            if ( X >= TestExtentSize / 2U )
            {
                if ( Covered.Readback[Offset] != Reference.Readback[Offset] or
                     Covered.Readback[Offset + 1ULL] != Reference.Readback[Offset + 1ULL] or
                     Covered.Readback[Offset + 2ULL] != Reference.Readback[Offset + 2ULL] )
                {
                    ++DifferingRightPixels;
                }
            }
            else
            {
                LeftGreenLoss += static_cast<Float32>( static_cast<UInt32>( Reference.Readback[Offset + 1ULL] ) ) -
                                 static_cast<Float32>( static_cast<UInt32>( Covered.Readback[Offset + 1ULL] ) );
            }
        }
    }
    LUMEN_CHECK_EQ( DifferingRightPixels, 0ULL );
    LUMEN_CHECK_TRUE( LeftGreenLoss > 0.0F );
}

} // namespace Lumen

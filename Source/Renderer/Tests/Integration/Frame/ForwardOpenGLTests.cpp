/**
 * @file ForwardOpenGLTests.cpp
 * @brief Real-device proof of the built-in forward pass and its readback.
 */

#include <Renderer/Backend/StartWithTestDevice.hpp>
#include <Renderer/Execution/Renderer.hpp>

#include <RHIOpenGL/RHIOpenGLModule.hpp>

#include <Integration/Frame/ForwardTestShaders.hpp>

#include <Camera/OrbitController.hpp>
#include <HAL/PlatformTime.hpp>
#include <Logging/Logger.hpp>
#include <Maths/Scalar.hpp>
#include <Meta/Reflection.hpp>
#include <Rendering/RenderSnapshotStream.hpp>
#include <Rendering/SceneExtractor.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{
    LUMEN_LOG_DEFINE_CATEGORY( LogForwardOpenGLTest, "ForwardOpenGLTest" );

    /** @brief Draws a triangle at the given distance of the camera, whose near plane is at 0.1, and expects it in the middle. */
    void CheckTriangleIsDrawn ( const Float32 InDistance )
    {
        const auto Module = RHIOpenGL::CreateRHIOpenGLModule();
        LUMEN_CHECK_HAS_VALUE( Module );
        const auto Device = ( *Module )->CreateDevice( RHI::FRHIDeviceDesc{} );
        LUMEN_CHECK_HAS_VALUE( Device );

        constexpr FRenderGeometryId GeometryId{ 1ULL };
        constexpr FRenderMaterialId MaterialId{ 1ULL };
        constexpr FRenderProxyId TriangleProxy{ 1ULL };
        constexpr FRenderProxyId CameraProxy{ 2ULL };
        constexpr Maths::FVec3f Positions[] = {
            Maths::FVec3f{ 0.0F, 0.62F, 0.0F },
            Maths::FVec3f{ -0.62F, -0.45F, 0.0F },
            Maths::FVec3f{ 0.62F, -0.45F, 0.0F },
        };
        constexpr Maths::FVec3f Colors[] = {
            Maths::FVec3f{ 1.0F, 0.25F, 0.2F },
            Maths::FVec3f{ 0.2F, 1.0F, 0.35F },
            Maths::FVec3f{ 0.25F, 0.45F, 1.0F },
        };
        constexpr UInt32 Indices[] = { 0U, 1U, 2U };

        const FOrbitCameraState OrbitState{ .Distance = InDistance, .Target = Maths::FVec3f{ 0.0F } };
        const FOrbitCameraBasis Basis = ComputeOrbitCamera( OrbitState );
        const FRenderCameraRecord Camera{
            .ProxyId    = CameraProxy,
            .View       = Maths::FMat4x4f::LookAt( Basis.Position, OrbitState.Target, Basis.Up ),
            .Projection = Maths::FMat4x4f::Perspective( 46.0F * Maths::DegToRad<Float32>, 1.0F, 0.1F, 100.0F ),
            .Flags      = ERenderCameraFlags::Active,
        };
        const FRenderTransformRecord Transforms[] = {
            FRenderTransformRecord{ .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
            FRenderTransformRecord{ .ProxyId = TriangleProxy, .Flags = ERenderTransformFlags::Visible },
        };
        const FRenderMeshRecord Mesh{
            .ProxyId        = TriangleProxy,
            .GeometryId     = GeometryId,
            .MaterialId     = MaterialId,
            .TransformIndex = 1ULL,
            .Flags          = ERenderMeshFlags::Visible,
        };

        FRenderSnapshotStream Stream(
            { .TransformCapacity = 4ULL, .MeshCapacity = 4ULL, .CameraCapacity = 4ULL, .LightCapacity = 4ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId    = 1ULL,
                                                    .FrameIndex = 1ULL,
                                                    .Transforms = TSpan<const FRenderTransformRecord>{ Transforms },
                                                    .Meshes     = TSpan<const FRenderMeshRecord>{ &Mesh, 1ULL },
                                                    .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } ) );

        FRenderer Renderer;
        LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = GeometryId,
                                                            .Positions = TSpan<const Maths::FVec3f>{ Positions },
                                                            .Colors    = TSpan<const Maths::FVec3f>{ Colors },
                                                            .Indices   = TSpan<const UInt32>{ Indices } } ) );
        LUMEN_CHECK_HAS_VALUE(
            Renderer.RegisterMaterial( { .Id      = MaterialId,
                                         .Shaders = MakeShared<const FRenderShaderSet>( MakeTriangleShaders() ),
                                         .Cull    = ERenderCullMode::None } ) );
        const FRendererDesc Desc{
            .SnapshotStream  = &Stream,
            .Extent          = { 64U, 64U, 1U },
            .NativeWindow    = {},
            .Backend         = ERendererBackend::OpenGL,
            .CommandCapacity = 64ULL,
            .Shaders         = {},
            .ProxyCapacity   = 4ULL,
            .AssetCapacity   = 4ULL,
            .Readback        = { 64ULL * 64ULL * 4ULL },
            .Feature         = {},
        };
        LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, *Device, Desc ) );

        const Float64 Deadline = HAL::FPlatformTime::Seconds() + 3.0;
        while ( not Renderer.RequestRender( 1ULL ).HasValue() and HAL::FPlatformTime::Seconds() < Deadline )
        {
            HAL::FPlatformTime::Sleep( 0.001 );
        }
        const Bool bHasTimestamps = ( *Device )->GetCapabilities().Supports( RHI::ERHICapabilityFlags::TimestampQueries );
        while ( HAL::FPlatformTime::Seconds() < Deadline )
        {
            static_cast<void>( Renderer.RequestRender( 1ULL ) );
            Renderer.SwapStatusBuffers();
            const Bool bMeasured = not bHasTimestamps or Renderer.GetStatus().GpuTimedFrameCount > 0ULL;
            if ( ( Renderer.GetStatus().ReadbackByteCount > 0ULL and bMeasured ) or
                 Renderer.GetStatus().Result == ERenderFrameResult::RHIError )
            {
                break;
            }
            HAL::FPlatformTime::Sleep( 0.001 );
        }
        Renderer.SwapStatusBuffers();
        const FRenderFrameStatus &Status = Renderer.GetStatus();
        LUMEN_LOG_DISPLAY( LogForwardOpenGLTest, "Frame result={}; readback={} bytes.", Meta::EnumName( Status.Result ),
                           Status.ReadbackByteCount );
        if ( const TOptional<FRendererError> &Error = Renderer.GetLastError() )
        {
            LUMEN_LOG_ERROR( LogForwardOpenGLTest, "Renderer error ({}): {}", Meta::EnumName( Error->Code ), Error->Message );
        }
        LUMEN_CHECK_TRUE( Status.DrawCallCount >= 1ULL );
        LUMEN_CHECK_EQ( Status.ReadbackByteCount, 64ULL * 64ULL * 4ULL );
        LUMEN_CHECK_EQ( Status.GpuTimedFrameCount > 0ULL, bHasTimestamps );
        LUMEN_CHECK_EQ( Status.GpuBusyNanoseconds > 0ULL, bHasTimestamps );
        LUMEN_CHECK_TRUE( Status.RenderBusyNanoseconds > 0ULL );
        LUMEN_CHECK_TRUE( Status.VideoMemoryBytes >= 64ULL * 64ULL * 4ULL );

        /**
         * INFO: Requests still queued may rewrite the single readback buffer while it drains.
         *       Stop and join first so no writer remains when the pixels are read below.
         */
        Renderer.RequestStop();
        Renderer.Join();

        const auto Readback = Renderer.GetReadbackData();
        LUMEN_CHECK_HAS_VALUE( Readback );
        USize ColoredPixels = 0ULL;
        for ( USize Index = 0ULL; Index < Readback->size(); Index += 4ULL )
        {
            if ( ( *Readback )[Index] != Byte{ 0U } or ( *Readback )[Index + 1ULL] != Byte{ 0U } or
                 ( *Readback )[Index + 2ULL] != Byte{ 0U } )
            {
                ++ColoredPixels;
            }
        }
        constexpr USize Center = ( 32ULL * 64ULL + 32ULL ) * 4ULL;
        LUMEN_LOG_DISPLAY( LogForwardOpenGLTest, "Readback contains {} colored pixels; center RGBA={},{},{},{}.", ColoredPixels,
                           ( *Readback )[Center], ( *Readback )[Center + 1ULL], ( *Readback )[Center + 2ULL],
                           ( *Readback )[Center + 3ULL] );
        LUMEN_CHECK_TRUE( ColoredPixels > 16ULL );
        LUMEN_CHECK_TRUE( ( *Readback )[Center] != Byte{ 0U } or ( *Readback )[Center + 1ULL] != Byte{ 0U } or
                          ( *Readback )[Center + 2ULL] != Byte{ 0U } );
    }

} // namespace

LUMEN_INTEGRATION_TEST( FForward_OpenGL, MaterialOnlyTriangleProducesColoredPixels )
{
    CheckTriangleIsDrawn( 4.0F );
}

/* */

LUMEN_INTEGRATION_TEST( FForward_OpenGL, GeometryJustBeyondTheNearPlaneIsDrawn )
{
    /** NOTE: Up to twice the near distance, a camera projection applied as is falls outside the clip space of the device. */
    CheckTriangleIsDrawn( 0.15F );
}

} // namespace Lumen

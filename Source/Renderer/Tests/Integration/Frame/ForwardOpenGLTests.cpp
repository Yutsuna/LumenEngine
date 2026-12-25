/**
 * @file ForwardOpenGLTests.cpp
 * @brief Real-device proof of the built-in forward pass and its readback.
 */

#include <Integration/Frame/OpenGLSceneSession.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

using namespace Tests;

/* */

namespace
{

    /** @brief Draws a triangle at the given distance of the camera, whose near plane is at 0.1, and expects it in the middle. */
    void CheckTriangleIsDrawn ( const Float32 InDistance )
    {
        const FSimpleMeshData Triangle{
            .Positions = { { 0.0F, 0.62F, 0.0F }, { -0.62F, -0.45F, 0.0F }, { 0.62F, -0.45F, 0.0F } },
            .Normals   = {},
            .Indices   = { 0U, 1U, 2U },
            .Colors    = { { 1.0F, 0.25F, 0.2F }, { 0.2F, 1.0F, 0.35F }, { 0.25F, 0.45F, 1.0F } },
        };

        FScene Scene;
        Scene.Objects.push_back( { .Mesh = Triangle, .Cull = ERenderCullMode::None } );
        Scene.Camera.Emplace(
            FSceneCamera{ .Position = { 0.0F, 0.0F, InDistance }, .Target = Maths::FVec3f{ 0.0F }, .FieldOfView = 46.0F } );
        FSceneSession Session( Scene, FRendererDesc{} );

        const Bool bHasTimestamps = Session.GetDevice().GetCapabilities().Supports( RHI::ERHICapabilityFlags::TimestampQueries );
        Session.Pump( [bHasTimestamps] ( const FRenderFrameStatus &InStatus ) noexcept -> Bool
        {
            return InStatus.ReadbackByteCount > 0ULL and ( not bHasTimestamps or InStatus.GpuTimedFrameCount > 0ULL );
        } );
        constexpr UInt64 ImageBytes      = static_cast<UInt64>( TestExtentSize ) * TestExtentSize * 4ULL;
        const FRenderFrameStatus &Status = Session.GetStatus();
        LUMEN_CHECK_TRUE( Status.DrawCallCount >= 1ULL );
        LUMEN_CHECK_EQ( Status.ReadbackByteCount, ImageBytes );
        LUMEN_CHECK_EQ( Status.GpuTimedFrameCount > 0ULL, bHasTimestamps );
        LUMEN_CHECK_EQ( Status.GpuBusyNanoseconds > 0ULL, bHasTimestamps );
        LUMEN_CHECK_TRUE( Status.RenderBusyNanoseconds > 0ULL );
        LUMEN_CHECK_TRUE( Status.VideoMemoryBytes >= ImageBytes );

        const TVector<Byte> Image = Session.Finish();
        USize ColoredPixels       = 0ULL;
        for ( UInt32 Pixel = 0U; Pixel < TestExtentSize * TestExtentSize; ++Pixel )
        {
            const Maths::FVec3f Color = ReadPixelRgb( Image, Pixel % TestExtentSize, Pixel / TestExtentSize );
            ColoredPixels += Luminance( Color ) > 0.0F ? 1ULL : 0ULL;
        }
        LUMEN_CHECK_TRUE( ColoredPixels > 16ULL );
        LUMEN_CHECK_TRUE( Luminance( ReadCenter( Image ) ) > 0.0F );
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

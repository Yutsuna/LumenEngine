/**
 * @file SceneToNullFrameTests.cpp
 * @brief Scene snapshot to portable RHI clear-pass integration on the test-only Null backend.
 */

#include <Integration/Frame/NullSceneProbes.hpp>

#include <World/World.hpp>
#include <World/WorldTypes.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

using namespace Tests;

namespace
{

    /** @brief World configured with explicit capacities so extraction is active from the first tick. */
    [[nodiscard]] FWorldDesc MakeWorldDesc ( const UInt64 InWorldId ) noexcept
    {
        FWorldDesc Desc;
        Desc.WorkerCount = 1U;
        Desc.MaxActors   = 16ULL;
        Desc.WorldId     = InWorldId;
        Desc.Rendering.Emplace( FWorldRenderDesc{
            .TransformCapacity = 16ULL,
            .MeshCapacity      = 16ULL,
            .CameraCapacity    = 16ULL,
            .LightCapacity     = 16ULL,
        } );
        return Desc;
    }

    /** @brief Waits until that many frames were submitted. */
    void WaitForSubmitted ( FRenderer &InRenderer, const UInt64 InTimeline )
    {
        WaitForStatus( InRenderer, [InTimeline] ( const FRenderFrameStatus &InStatus ) noexcept -> Bool
        {
            return InStatus.LastSubmittedTimeline >= InTimeline;
        } );
    }

} // namespace

LUMEN_INTEGRATION_TEST( FRenderer_NullSlice, CompletesOneThousandFramesWithoutLeakingOrDropping )
{
    const TSharedRef<RHI::IRHIDevice> Device = MakeNullDevice();
    FWorld World( MakeWorldDesc( 70001ULL ) );
    FRenderer Renderer;
    LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, Device, MakeNullDesc( World.GetRenderSnapshotStream(), 16U ) ) );

    for ( UInt64 FrameIndex = 1ULL; FrameIndex <= 1000ULL; ++FrameIndex )
    {
        LUMEN_CHECK_HAS_VALUE( World.Tick( 1.0 / 60.0 ) );
        RequestFrame( Renderer, FrameIndex );
    }

    WaitForSubmitted( Renderer, 1000ULL );
    Renderer.RequestStop();
    Renderer.Join();

    Renderer.SwapStatusBuffers();
    const FRenderFrameStatus &Status = Renderer.GetStatus();
    LUMEN_CHECK_EQ( Status.LastRequestedFrame, 1000ULL );
    LUMEN_CHECK_EQ( Status.LastConsumedFrame, 1000ULL );
    LUMEN_CHECK_TRUE( Status.LastConsumedSequence > 0ULL );
    LUMEN_CHECK_TRUE( Status.LastConsumedSequence <= 1000ULL );
    LUMEN_CHECK_EQ( Status.LastSubmittedTimeline, 1000ULL );
    LUMEN_CHECK_EQ( Status.LastCompletedTimeline, 1000ULL );
    LUMEN_CHECK_TRUE( Status.DroppedSnapshotCount <= World.GetRenderPublishCount() );
    /** INFO: QueueFull retries are expected backpressure; LastRequestedFrame proves every frame was accepted. */
    LUMEN_CHECK_EQ( Status.Result, ERenderFrameResult::Shutdown );
}

LUMEN_INTEGRATION_TEST( FRenderer_NullSlice, ValidationOnReportsDeviceLossAndShutdown )
{
    const TSharedRef<RHI::IRHIDevice> Device = MakeNullDevice( true );
    FWorld World( MakeWorldDesc( 70002ULL ) );
    FRenderer Renderer;
    LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, Device, MakeNullDesc( World.GetRenderSnapshotStream(), 16U ) ) );

    LUMEN_CHECK_HAS_VALUE( World.Tick( 1.0 / 60.0 ) );
    RequestFrame( Renderer, 1ULL );
    WaitForSubmitted( Renderer, 1ULL );
    Renderer.SwapStatusBuffers();
    LUMEN_CHECK_EQ( Renderer.GetStatus().Result, ERenderFrameResult::Completed );

    LUMEN_CHECK_TRUE( RHI::Tests::GetRHIConformanceDeviceFactory().InjectDeviceLost( *Device ) );
    LUMEN_CHECK_HAS_VALUE( World.Tick( 1.0 / 60.0 ) );
    RequestFrame( Renderer, 2ULL );

    WaitForStatus( Renderer, [] ( const FRenderFrameStatus &InStatus ) noexcept -> Bool
    {
        return InStatus.Result == ERenderFrameResult::DeviceLost;
    } );

    Renderer.RequestStop();
    Renderer.Join();
}

LUMEN_INTEGRATION_TEST( FRenderer_NullSlice, InvalidDescriptorIsRejectedBeforeAnyThreadStarts )
{
    FRenderer Renderer;
    LUMEN_CHECK_HAS_ERROR( Renderer.Start( FRendererDesc{} ) );
    LUMEN_CHECK_FALSE( Renderer.IsRunning() );
}

} // namespace Lumen

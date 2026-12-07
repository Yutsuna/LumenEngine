/**
 * @file RenderFrameLoop.cpp
 * @brief Implements the per-frame orchestration.
 */

#include <Logging/Logger.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Device/RHIDeviceStatus.hpp>
#include <Renderer/Backend/RenderPassEncoderAdapter.hpp>
#include <Renderer/Execution/RenderFrameLoop.hpp>
#include <Rendering/RenderSnapshotStream.hpp>
#include <Rendering/RenderSnapshotView.hpp>
#include <utility>

/**
 * Private
 */

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogRenderer, "Renderer" );

/** @brief Single mapping from component failures to observable frame results. */
[[nodiscard]] Lumen::ERenderFrameResult ToFrameResult ( const Lumen::ERendererError InError ) noexcept
{
    switch ( InError )
    {
    case Lumen::ERendererError::SwapchainOutOfDate:
        return Lumen::ERenderFrameResult::SwapchainOutOfDate;
    case Lumen::ERendererError::GraphFailed:
        return Lumen::ERenderFrameResult::GraphError;
    case Lumen::ERendererError::CapacityExceeded:
        return Lumen::ERenderFrameResult::CapacityExceeded;
    default:
        return Lumen::ERenderFrameResult::RHIError;
    }
}

/* */

[[nodiscard]] Lumen::RHI::FRHIColorClearValue ComputeClear ( const Lumen::FRenderSnapshotView &InView ) noexcept
{
    const Lumen::Float32 Intensity = static_cast<Lumen::Float32>( InView.Header.SnapshotSequence % 256ULL ) / 255.0F;
    return Lumen::RHI::FRHIColorClearValue{ .Color = { Intensity, Intensity, Intensity, 1.0F } };
}

} // namespace

/**
 * Public
 */

Lumen::FRenderFrameLoop::FRenderFrameLoop ( FRenderFrameResources &InResources,
                                            FRendererAssets &InAssets,
                                            FRenderFeatureHost &InHost,
                                            TSharedPtr<IRenderFeature> InFeature,
                                            FRenderSnapshotStream &InStream,
                                            RHI::IRHIDevice &InDevice ) noexcept
    : Resources( InResources ), Assets( InAssets ), Host( InHost ), Feature( std::move( InFeature ) ), Stream( InStream ),
      Device( InDevice )
{
}

/* */

void Lumen::FRenderFrameLoop::Render ( const FRenderFrameRequest &InFrame, FRenderFrameStatus &InOutStatus ) noexcept
{
    InOutStatus.LastRequestedFrame = InFrame.FrameIndex;

    const RHI::ERHIDeviceStatus DeviceStatus = Device.GetStatus();
    if ( DeviceStatus != RHI::ERHIDeviceStatus::Ready ) [[unlikely]]
    {
        InOutStatus.Result =
            DeviceStatus == RHI::ERHIDeviceStatus::Lost ? ERenderFrameResult::DeviceLost : ERenderFrameResult::DeviceClosed;
        return;
    }

    FRenderFrameChannel &Channel = Resources.Channel;
    if ( Channel.HasSubmitted() )
    {
        if ( not Channel.WaitPrevious( 0.0F ) )
        {
            InOutStatus.Result = Resources.Presenter and Resources.Presenter->HasAcquired() ? ERenderFrameResult::Enqueued
                                                                                            : ERenderFrameResult::Dropped;
            return;
        }
        InOutStatus.LastCompletedTimeline = Channel.GetPreviousValue();
        if ( not CompletePrevious( InOutStatus ) )
        {
            return;
        }
    }

    /**
     * INFO: The render executor is the only reader allowed to swap this stream.
     */
    static_cast<void>( Stream.SwapReadBuffers() );
    const FRenderSnapshotView View   = Stream.GetReadSnapshot();
    InOutStatus.LastConsumedFrame    = InFrame.FrameIndex;
    InOutStatus.LastConsumedSequence = View.Header.SnapshotSequence;
    InOutStatus.DroppedSnapshotCount = Stream.GetDroppedSnapshotCount();
    /**
     * INFO: Snapshot sequences start at one; a zero WorldId is the only "no publication yet" marker.
     */
    if ( View.Header.WorldId == 0ULL )
    {
        InOutStatus.Result = ERenderFrameResult::Idle;
        return;
    }

    if ( Resources.ForwardPass )
    {
        if ( not Assets.SyncProxies( View ).HasValue() ) [[unlikely]]
        {
            InOutStatus.Result = ERenderFrameResult::CapacityExceeded;
            return;
        }
        InOutStatus.ProxyCount = static_cast<UInt64>( Assets.GetSize() );
    }

    if ( Resources.Presenter )
    {
        const TExpected<void, ERendererError> Acquired = Resources.Presenter->Acquire();
        if ( not Acquired ) [[unlikely]]
        {
            InOutStatus.Result = ToFrameResult( Acquired.Error() );
            return;
        }
        if ( Resources.Presenter->IsSuboptimal() )
        {
            InOutStatus.Result = ERenderFrameResult::SwapchainSuboptimal;
        }
    }

    const FRenderFrameInput Frame{
        .Snapshot = View,
        .Texture  = Resources.Presenter ? Resources.Presenter->GetAcquiredTexture() : Resources.Target.GetTexture(),
        .View     = Resources.Presenter ? Resources.Presenter->GetAcquiredView() : Resources.Target.GetView(),
        .Extent   = Resources.Target.GetExtent(),
        .Clear    = ComputeClear( View ),
    };
    if ( not RecordFrame( Frame, InOutStatus ) or not SubmitFrame( InOutStatus ) )
    {
        Host.DiscardStates();
        return;
    }
}

/* */

void Lumen::FRenderFrameLoop::Resize ( const FRenderExtent3D &InExtent, FRenderFrameStatus &InOutStatus ) noexcept
{
    const RHI::FRHIExtent3D Extent{ InExtent.Width, InExtent.Height, InExtent.Depth };
    if ( Extent == Resources.Target.GetExtent() )
    {
        return;
    }
    FRenderFrameChannel &Channel = Resources.Channel;
    if ( Channel.HasSubmitted() )
    {
        if ( not Channel.WaitPrevious( 1.0F ) ) [[unlikely]]
        {
            InOutStatus.Result = ERenderFrameResult::RHIError;
            return;
        }
        if ( not CompletePrevious( InOutStatus ) )
        {
            return;
        }
    }
    /**
     * INFO: Both resizes use the NEW extent; the swapchain and the offscreen target stay in sync.
     */
    if ( Resources.Presenter and not Resources.Presenter->Resize( Extent ).HasValue() ) [[unlikely]]
    {
        InOutStatus.Result = ERenderFrameResult::RHIError;
        return;
    }
    if ( not Resources.Target.Resize( Device, Extent ).HasValue() ) [[unlikely]]
    {
        InOutStatus.Result = ERenderFrameResult::RHIError;
        return;
    }
    InOutStatus.Extent = InExtent;
    if ( Feature and not Feature->Resize( InExtent ).HasValue() ) [[unlikely]]
    {
        InOutStatus.Result = ERenderFrameResult::RHIError;
    }
}

/* */

void Lumen::FRenderFrameLoop::Shutdown ( FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( Resources.Channel.HasSubmitted() and Resources.Channel.WaitPrevious( 1.0F ) )
    {
        MapReadback( InOutStatus );
        PresentAcquired( InOutStatus );
    }
    InOutStatus.Result = ERenderFrameResult::Shutdown;
}

/**
 * Private
 */

Lumen::Bool Lumen::FRenderFrameLoop::CompletePrevious ( FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( Resources.Presenter and Resources.Presenter->HasAcquired() )
    {
        PresentAcquired( InOutStatus );
    }
    else
    {
        MapReadback( InOutStatus );
    }
    if ( InOutStatus.Result == ERenderFrameResult::RHIError )
    {
        return false;
    }
    if ( not Resources.Channel.ResetAllocator().HasValue() ) [[unlikely]]
    {
        InOutStatus.Result = ERenderFrameResult::RHIError;
        return false;
    }
    return true;
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::RecordFrame ( const FRenderFrameInput &InFrame, FRenderFrameStatus &InOutStatus ) noexcept
{
    RHI::IRHICommandList &CommandList = Resources.Channel.GetCommandList();
    if ( not CommandList.Begin().HasValue() ) [[unlikely]]
    {
        InOutStatus.Result = ERenderFrameResult::RHIError;
        return false;
    }
    if ( Feature ? not RecordFeature( InFrame, InOutStatus ) : not RecordDefault( InFrame, InOutStatus ) )
    {
        return false;
    }
    if ( Resources.Readback )
    {
        const TExpected<void, ERendererError> Copied =
            Resources.Readback->RecordCopy( CommandList, InFrame.Texture, InFrame.Extent );
        if ( not Copied ) [[unlikely]]
        {
            InOutStatus.Result = ToFrameResult( Copied.Error() );
            return false;
        }
    }
    if ( not CommandList.End().HasValue() ) [[unlikely]]
    {
        InOutStatus.Result = ERenderFrameResult::RHIError;
        return false;
    }
    return true;
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::RecordDefault ( const FRenderFrameInput &InFrame, FRenderFrameStatus &InOutStatus ) noexcept
{
    RHI::IRHICommandList &CommandList = Resources.Channel.GetCommandList();
    if ( Resources.ForwardPass )
    {
        const TExpected<UInt32, ERendererError> Draws = Resources.ForwardPass->Record( CommandList, InFrame, Assets );
        if ( not Draws ) [[unlikely]]
        {
            InOutStatus.Result = ToFrameResult( Draws.Error() );
            return false;
        }
        InOutStatus.DrawCallCount += *Draws;
        return true;
    }
    SetRenderingTarget( ClearDesc, InFrame.View, InFrame.Extent, InFrame.Clear );
    if ( not CommandList.BeginRendering( ClearDesc ).HasValue() or not CommandList.EndRendering().HasValue() ) [[unlikely]]
    {
        InOutStatus.Result = ERenderFrameResult::RHIError;
        return false;
    }
    return true;
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::RecordFeature ( const FRenderFrameInput &InFrame, FRenderFrameStatus &InOutStatus ) noexcept
{
    const TPair<FRenderTextureRef, FRenderTextureViewRef> Wrapped = Host.WrapExternalTexture( InFrame.Texture, InFrame.View );
    FRenderPassEncoderAdapter Encoder( Resources.Channel.GetCommandList() );
    const FRenderFrameExtensionContext Context{
        .Snapshot      = InFrame.Snapshot,
        .Host          = Host,
        .Encoder       = Encoder,
        .TargetTexture = Wrapped.first,
        .TargetView    = Wrapped.second,
        .Extent        = { .Width = InFrame.Extent.Width, .Height = InFrame.Extent.Height, .Depth = InFrame.Extent.Depth },
        .Status        = InOutStatus,
    };
    const FRenderExtensionExpected Recorded = Feature->Record( Context );
    if ( not Recorded ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LogRenderer, "Frame extension record failed: {}", Recorded.Error().Message );
        InOutStatus.Result = ERenderFrameResult::RHIError;
        return false;
    }
    return true;
}

/* */

Lumen::Bool Lumen::FRenderFrameLoop::SubmitFrame ( FRenderFrameStatus &InOutStatus ) noexcept
{
    TSharedPtr<RHI::IRHISemaphore> AcquireSemaphore;
    TSharedPtr<RHI::IRHISemaphore> PresentSemaphore;
    if ( Resources.Presenter )
    {
        AcquireSemaphore = Resources.Presenter->GetAcquireSemaphore();
        PresentSemaphore = Resources.Presenter->GetRenderComplete();
    }
    const TExpected<UInt64, ERendererError> Value = Resources.Channel.Submit( AcquireSemaphore, PresentSemaphore );
    if ( not Value ) [[unlikely]]
    {
        InOutStatus.Result = ERenderFrameResult::RHIError;
        return false;
    }
    InOutStatus.LastSubmittedTimeline = *Value;
    if ( Feature )
    {
        Feature->Commit( *Value, InOutStatus );
        Host.CommitStates();
    }
    if ( not Resources.Channel.IsComplete( *Value ) )
    {
        InOutStatus.Result = ERenderFrameResult::Enqueued;
        return true;
    }
    InOutStatus.LastCompletedTimeline = *Value;
    if ( InOutStatus.Result != ERenderFrameResult::SwapchainSuboptimal )
    {
        InOutStatus.Result = ERenderFrameResult::Completed;
    }
    MapReadback( InOutStatus );
    PresentAcquired( InOutStatus );
    return true;
}

/* */

void Lumen::FRenderFrameLoop::PresentAcquired ( FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( not Resources.Presenter or not Resources.Presenter->HasAcquired() )
    {
        return;
    }
    const TExpected<void, ERendererError> Presented = Resources.Presenter->Present( Resources.Channel.GetQueue() );
    if ( not Presented ) [[unlikely]]
    {
        InOutStatus.Result = ToFrameResult( Presented.Error() );
        return;
    }
    ++InOutStatus.PresentCount;
    if ( InOutStatus.Result == ERenderFrameResult::SwapchainSuboptimal or InOutStatus.Result == ERenderFrameResult::Enqueued or
         InOutStatus.Result == ERenderFrameResult::Completed )
    {
        InOutStatus.Result = ERenderFrameResult::Presented;
    }
}

/* */

void Lumen::FRenderFrameLoop::MapReadback ( FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( not Resources.Readback or not Resources.Readback->Map().HasValue() )
    {
        return;
    }
    /**
     * INFO: The span points into the readback ring; valid until the next consumed frame reuses it.
     */
    InOutStatus.ReadbackByteCount = static_cast<UInt64>( Resources.Readback->GetData()->size() );
    if ( InOutStatus.Result != ERenderFrameResult::RHIError )
    {
        InOutStatus.Result = ERenderFrameResult::ReadbackReady;
    }
}

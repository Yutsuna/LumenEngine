/**
 * @file RenderFrameChannel.cpp
 * @brief Implements the graphics submission channel.
 */

#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Synchronization/RHISemaphoreDesc.hpp>

#include <Renderer/Execution/RenderExecutionError.hpp>
#include <Renderer/Execution/RenderFrameChannel.hpp>

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderFrameChannel, Lumen::ERendererError>
Lumen::FRenderFrameChannel::Create ( RHI::IRHIDevice &InDevice ) noexcept
{
    /**
     * INFO: Acquire the primary graphics queue; all frame submissions are routed through it.
     */

    const TExpected QueueResult = InDevice.GetQueue( RHI::ERHIQueueType::Graphics, 0U );
    if ( not QueueResult ) [[unlikely]]
    {
        return RenderCreationFailed();
    }

    /**
     * INFO: Create the graphics command allocator backing the frame command list; it is reset between frames.
     */

    const TExpected AllocatorResult = InDevice.CreateCommandAllocator( RHI::ERHIQueueType::Graphics );
    if ( not AllocatorResult ) [[unlikely]]
    {
        return RenderCreationFailed();
    }

    /**
     * INFO: Create the command list from that allocator; frame features record their GPU work into it.
     */

    const TExpected ListResult = InDevice.CreateCommandList( *AllocatorResult );
    if ( not ListResult ) [[unlikely]]
    {
        return RenderCreationFailed();
    }

    /**
     * INFO: Create the timeline semaphore at zero; each submission signals the next value for CPU/GPU sync.
     */

    const TExpected TimelineResult =
        InDevice.CreateSemaphore( { .Type = RHI::ERHISemaphoreType::Timeline, .InitialValue = 0ULL, .DebugName = {} } );
    if ( not TimelineResult ) [[unlikely]]
    {
        return RenderCreationFailed();
    }

    return FRenderFrameChannel( *QueueResult, *AllocatorResult, *ListResult, *TimelineResult );
}

/* */

Lumen::RHI::IRHIQueue &Lumen::FRenderFrameChannel::GetQueue () const noexcept
{
    return *Queue;
}

/* */

Lumen::RHI::IRHICommandList &Lumen::FRenderFrameChannel::GetCommandList () const noexcept
{
    return *CommandList;
}

/* */

Lumen::UInt64 Lumen::FRenderFrameChannel::GetPreviousValue () const noexcept
{
    return PreviousValue;
}

/* */

Lumen::Bool Lumen::FRenderFrameChannel::HasSubmitted () const noexcept
{
    return bHasSubmitted;
}

/* */

Lumen::Bool Lumen::FRenderFrameChannel::WaitPrevious ( const Float32 InTimeoutSeconds ) noexcept
{
    return ( *Queue ).Wait( { PreviousValue }, static_cast<Float64>( InTimeoutSeconds ) ).HasValue();
}

/* */

Lumen::Bool Lumen::FRenderFrameChannel::IsComplete ( const UInt64 InValue ) noexcept
{
    return ( *Queue ).Wait( { InValue }, 0.0 ).HasValue();
}

/* */

Lumen::TExpected<void, Lumen::ERendererError> Lumen::FRenderFrameChannel::ResetAllocator () noexcept
{
    if ( not Allocator->Reset( ( *Queue ).GetCompletedValue() ).HasValue() ) [[unlikely]]
    {
        return RenderRHIError();
    }
    return {};
}

/* */

void Lumen::FRenderFrameChannel::SyncTimeline () noexcept
{
    /**
     * INFO: Asset uploads are control-time submissions; the frame timeline must continue past them.
     */

    PreviousValue = ( *Queue ).GetCompletedValue().Value;
}

/* */

Lumen::TExpected<Lumen::UInt64, Lumen::ERendererError>
Lumen::FRenderFrameChannel::Submit ( const TSharedPtr<RHI::IRHISemaphore> &InAcquireSemaphore,
                                     const TSharedPtr<RHI::IRHISemaphore> &InPresentSemaphore ) noexcept
{
    const UInt64 Completed = ( *Queue ).GetCompletedValue().Value;
    const UInt64 Value     = ( Completed > PreviousValue ? Completed : PreviousValue ) + 1ULL;

    /**
     * INFO: Rebuild the submit description from scratch so no waits or signals leak from the previous frame.
     */

    SubmitDesc.CommandLists.clear();
    SubmitDesc.Waits.clear();
    SubmitDesc.Signals.clear();
    SubmitDesc.CommandLists.push_back( CommandList );
    SubmitDesc.Signals.push_back( { .Semaphore = Timeline, .Value = Value } );

    /**
     * INFO: Wait on the acquire semaphore, when present, so execution starts only once the image is ready.
     */

    if ( InAcquireSemaphore )
    {
        SubmitDesc.Waits.push_back( { .Semaphore = InAcquireSemaphore, .Value = 1ULL } );
    }

    /**
     * INFO: Signal the present semaphore, when present, so presentation can proceed once this frame completes.
     */

    if ( InPresentSemaphore )
    {
        SubmitDesc.Signals.push_back( { .Semaphore = InPresentSemaphore, .Value = 1ULL } );
    }

    /**
     * INFO: Declare this submission's expected timeline value so its completion can be polled or awaited.
     */

    SubmitDesc.Completion = { Value };

    /**
     * INFO: Submit to the graphics queue; the tracked timeline state only advances on success.
     */

    if ( not( *Queue ).Submit( SubmitDesc ).HasValue() ) [[unlikely]]
    {
        return RenderRHIError();
    }

    PreviousValue = Value;
    bHasSubmitted = true;
    return Value;
}

/**
 * Private
 */

Lumen::FRenderFrameChannel::FRenderFrameChannel ( TSharedRef<RHI::IRHIQueue> InQueue,
                                                  TSharedRef<RHI::IRHICommandAllocator> InAllocator,
                                                  TSharedRef<RHI::IRHICommandList> InCommandList,
                                                  TSharedRef<RHI::IRHISemaphore> InTimeline ) noexcept
    : Queue( std::move( InQueue ) ), Allocator( std::move( InAllocator ) ), CommandList( std::move( InCommandList ) ),
      Timeline( std::move( InTimeline ) )
{
    /* */
}

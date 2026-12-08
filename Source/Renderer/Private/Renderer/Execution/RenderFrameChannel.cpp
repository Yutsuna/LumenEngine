/**
 * @file RenderFrameChannel.cpp
 * @brief Implements the graphics submission channel.
 */

#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Synchronization/RHISemaphoreDesc.hpp>

#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RenderFrameChannel.hpp>

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderFrameChannel, Lumen::FRendererError>
Lumen::FRenderFrameChannel::Create ( RHI::IRHIDevice &InDevice ) noexcept
{
    /**
     * INFO: Acquire the primary graphics queue; all frame submissions are routed through it.
     */

    LUMEN_EXPECT( Queue, InDevice.GetQueue( RHI::ERHIQueueType::Graphics, 0U ) );

    /**
     * INFO: Create the graphics command allocator backing the frame command list; it is reset between frames.
     */

    LUMEN_EXPECT( Allocator, InDevice.CreateCommandAllocator( RHI::ERHIQueueType::Graphics ) );

    /**
     * INFO: Create the command list from that allocator; frame features record their GPU work into it.
     */

    LUMEN_EXPECT( List, InDevice.CreateCommandList( Allocator ) );

    /**
     * INFO: Create the timeline semaphore at zero; each submission signals the next value for CPU/GPU sync.
     */

    LUMEN_EXPECT( Timeline, InDevice.CreateSemaphore(
                                { .Type = RHI::ERHISemaphoreType::Timeline, .InitialValue = 0ULL, .DebugName = {} } ) );

    return FRenderFrameChannel( Queue, Allocator, List, Timeline );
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

Lumen::RHI::FRHIExpected Lumen::FRenderFrameChannel::WaitPrevious ( const Float32 InTimeoutSeconds ) noexcept
{
    return ( *Queue ).Wait( { PreviousValue }, static_cast<Float64>( InTimeoutSeconds ) );
}

/* */

Lumen::RHI::FRHIExpected Lumen::FRenderFrameChannel::IsComplete ( const UInt64 InValue ) noexcept
{
    return ( *Queue ).Wait( { InValue }, 0.0 );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderFrameChannel::ResetAllocator () noexcept
{
    LUMEN_TRY_EXPECT_ERROR( Allocator->Reset( ( *Queue ).GetCompletedValue() ) );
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

Lumen::TExpected<Lumen::UInt64, Lumen::FRendererError>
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

    LUMEN_TRY_EXPECT_ERROR( ( *Queue ).Submit( SubmitDesc ) );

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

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

    LUMEN_EXPECT( FirstSlot, CreateSlot( InDevice ) );
    LUMEN_EXPECT( SecondSlot, CreateSlot( InDevice ) );

    /**
     * INFO: Create the timeline semaphore at zero; each submission signals the next value for CPU/GPU sync.
     */

    LUMEN_EXPECT( Timeline, InDevice.CreateSemaphore(
                                { .Type = RHI::ERHISemaphoreType::Timeline, .InitialValue = 0ULL, .DebugName = {} } ) );

    return FRenderFrameChannel( Queue, { std::move( FirstSlot ), std::move( SecondSlot ) }, Timeline );
}

/* */

Lumen::RHI::IRHIQueue &Lumen::FRenderFrameChannel::GetQueue () const noexcept
{
    return *Queue;
}

/* */

Lumen::RHI::IRHICommandList &Lumen::FRenderFrameChannel::GetCommandList () const noexcept
{
    return *Slots[SlotIndex].CommandList;
}

/* */

Lumen::UInt64 Lumen::FRenderFrameChannel::GetPreviousValue () const noexcept
{
    return PreviousValue;
}

/* */

Lumen::UInt64 Lumen::FRenderFrameChannel::GetReusableValue () const noexcept
{
    return Slots[SlotIndex].Value;
}

/* */

Lumen::Bool Lumen::FRenderFrameChannel::HasSubmitted () const noexcept
{
    return bHasSubmitted;
}

/* */

Lumen::RHI::FRHIExpected Lumen::FRenderFrameChannel::WaitPrevious ( const Float32 InTimeoutSeconds ) noexcept
{
    return WaitFor( PreviousValue, InTimeoutSeconds );
}

/* */

Lumen::RHI::FRHIExpected Lumen::FRenderFrameChannel::WaitFor ( const UInt64 InValue, const Float32 InTimeoutSeconds ) noexcept
{
    return ( *Queue ).Wait( { InValue }, static_cast<Float64>( InTimeoutSeconds ) );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderFrameChannel::ResetAllocator () noexcept
{
    LUMEN_TRY( Slots[SlotIndex].Allocator->Reset( ( *Queue ).GetCompletedValue() ) );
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
Lumen::FRenderFrameChannel::Submit ( const TSharedPtr<RHI::IRHISemaphore> &InAcquireSemaphore ) noexcept
{
    const UInt64 Completed = ( *Queue ).GetCompletedValue().Value;
    const UInt64 Value     = ( Completed > PreviousValue ? Completed : PreviousValue ) + 1ULL;

    /**
     * INFO: Rebuild the submit description from scratch so no waits or signals leak from the previous frame.
     */

    SubmitDesc.CommandLists.clear();
    SubmitDesc.Waits.clear();
    SubmitDesc.Signals.clear();
    SubmitDesc.CommandLists.push_back( Slots[SlotIndex].CommandList );
    SubmitDesc.Signals.push_back( { .Semaphore = Timeline, .Value = Value } );

    /**
     * INFO: Wait on the acquire semaphore, when present, so execution starts only once the image is ready.
     */

    if ( InAcquireSemaphore )
    {
        SubmitDesc.Waits.push_back( { .Semaphore = InAcquireSemaphore, .Value = 1ULL } );
    }

    /**
     * INFO: Declare this submission's expected timeline value so its completion can be polled or awaited.
     */

    SubmitDesc.Completion = { Value };

    /**
     * INFO: Submit to the graphics queue; the tracked timeline state only advances on success.
     */

    LUMEN_TRY( ( *Queue ).Submit( SubmitDesc ) );

    Slots[SlotIndex].Value = Value;
    SlotIndex              = ( SlotIndex + 1ULL ) % SlotCount;
    PreviousValue          = Value;
    bHasSubmitted          = true;
    return Value;
}

/**
 * Private
 */

Lumen::TExpected<Lumen::FRenderFrameChannel::FSlot, Lumen::FRendererError>
Lumen::FRenderFrameChannel::CreateSlot ( RHI::IRHIDevice &InDevice ) noexcept
{
    LUMEN_EXPECT( Allocator, InDevice.CreateCommandAllocator( RHI::ERHIQueueType::Graphics ) );
    LUMEN_EXPECT( CommandList, InDevice.CreateCommandList( Allocator ) );
    return FSlot{ .Allocator = Allocator, .CommandList = CommandList };
}

/* */

Lumen::FRenderFrameChannel::FRenderFrameChannel ( TSharedRef<RHI::IRHIQueue> InQueue,
                                                  TArray<FSlot, SlotCount> InSlots,
                                                  TSharedRef<RHI::IRHISemaphore> InTimeline ) noexcept
    : Queue( std::move( InQueue ) ), Slots( std::move( InSlots ) ), Timeline( std::move( InTimeline ) )
{
    /* */
}

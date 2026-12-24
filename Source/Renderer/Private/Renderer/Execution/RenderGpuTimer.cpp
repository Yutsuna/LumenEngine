/**
 * @file RenderGpuTimer.cpp
 * @brief Implements the GPU time of a frame.
 */

#include <RHI/Device/IRHIDevice.hpp>

#include <Renderer/Execution/RenderGpuTimer.hpp>

#include <utility>

/**
 * Public
 */

Lumen::FRenderGpuTimer Lumen::FRenderGpuTimer::Create ( RHI::IRHIDevice &InDevice ) noexcept
{
    TOptional<TSharedRef<RHI::IRHIQueryPool>> Pool;
    if ( InDevice.GetCapabilities().Supports( RHI::ERHICapabilityFlags::TimestampQueries ) )
    {
        const TExpected<TSharedRef<RHI::IRHIQueryPool>, RHI::FRHIError> Created = InDevice.CreateQueryPool( {
            .Type      = RHI::ERHIQueryType::Timestamp,
            .Count     = static_cast<UInt32>( FRenderFrameChannel::SlotCount * MarksPerFrame ),
            .QueueType = RHI::ERHIQueueType::Graphics,
        } );
        if ( Created )
        {
            Pool.Emplace( *Created );
        }
    }
    return FRenderGpuTimer( std::move( Pool ), InDevice.GetLimits().TimestampPeriod );
}

/* */

void Lumen::FRenderGpuTimer::Begin ( RHI::IRHICommandList &InCommandList ) noexcept
{
    bMarked = Pool and not Slots[SlotIndex] and Mark( InCommandList, 0ULL );
}

/* */

void Lumen::FRenderGpuTimer::End ( RHI::IRHICommandList &InCommandList ) noexcept
{
    bMarked = bMarked and Mark( InCommandList, 1ULL );
}

/* */

void Lumen::FRenderGpuTimer::Commit ( const UInt64 InValue ) noexcept
{
    if ( not bMarked )
    {
        return;
    }
    bMarked = false;
    Slots[SlotIndex].Emplace( InValue );
    SlotIndex = ( SlotIndex + 1ULL ) % Slots.size();
}

/* */

void Lumen::FRenderGpuTimer::Discard () noexcept
{
    /**
     * INFO: A timestamp the GPU will never write stays reserved until the pool is reset.
     */

    if ( Pool )
    {
        ( *Pool )->Reset();
    }
    Slots   = {};
    bMarked = false;
}

/* */

void Lumen::FRenderGpuTimer::Collect ( const RHI::FRHITimelineValue InCompleted, FRenderFrameStatus &InOutStatus ) noexcept
{
    for ( USize Index = 0ULL; Index < Slots.size(); ++Index )
    {
        if ( not Slots[Index] or *Slots[Index] > InCompleted.Value )
        {
            continue;
        }

        /**
         * INFO: The end of a frame does not promise its timestamps: until they are there, the slot measures nothing else.
         */

        TArray<UInt64, MarksPerFrame> Ticks{};
        if ( not( *Pool )->ReadResults( static_cast<UInt32>( Index * MarksPerFrame ), static_cast<UInt32>( MarksPerFrame ), Ticks,
                                        InCompleted ) )
        {
            continue;
        }
        Slots[Index].Reset();

        /**
         * INFO: 0 is not a time: the backend writes it for a timestamp the GPU did not give in time.
         */

        if ( Ticks.front() > 0ULL and Ticks.back() > Ticks.front() )
        {
            ++InOutStatus.GpuTimedFrameCount;
            InOutStatus.GpuBusyNanoseconds += ( Ticks.back() - Ticks.front() ) * NanosecondsPerTick;
        }
    }
}

/**
 * Private
 */

Lumen::FRenderGpuTimer::FRenderGpuTimer ( TOptional<TSharedRef<RHI::IRHIQueryPool>> InPool,
                                          const UInt64 InNanosecondsPerTick ) noexcept
    : Pool( std::move( InPool ) ), NanosecondsPerTick( InNanosecondsPerTick )
{
    /* */
}

/* */

Lumen::Bool Lumen::FRenderGpuTimer::Mark ( RHI::IRHICommandList &InCommandList, const USize InMark ) noexcept
{
    const UInt32 Query = static_cast<UInt32>( SlotIndex * MarksPerFrame + InMark );
    return InCommandList.BeginQuery( *Pool, Query ).HasValue() and InCommandList.EndQuery( *Pool, Query ).HasValue();
}

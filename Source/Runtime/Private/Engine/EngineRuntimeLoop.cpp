/**
 * @file EngineRuntimeLoop.cpp
 * @brief Ordered frame loop, frame pacing and OS exit signal handling.
 */

#include <Engine/EngineRuntimeLoop.hpp>

#include <HAL/PlatformSignal.hpp>
#include <HAL/PlatformTime.hpp>

#include <Maths/Scalar.hpp>
#include <Thread/Thread.hpp>

/**
 * Private
 */

namespace
{

/* */

Lumen::TAtomic<Lumen::Bool> GRuntimeSignalExitRequested{ false };

/* */

void OnRuntimeExitSignal ( const Lumen::HAL::ESystemSignal::Type InSignal ) noexcept
{
    static_cast<void>( InSignal );
    GRuntimeSignalExitRequested.store( true, std::memory_order_release );
}

/* */

Lumen::Float64 WaitUntil ( const Lumen::Float64 InDeadline ) noexcept
{

    /**
     * TODO: REWRITE WaitUntil maybe move it to a time object like HAL::FPlatformTime
     */

    static constexpr Lumen::Float64 SpinMargin = 0.0015;
    Lumen::Float64 NowSeconds                  = Lumen::HAL::FPlatformTime::Seconds();

    if ( const Lumen::Float64 Remaining = InDeadline - NowSeconds; Remaining > SpinMargin )
    {
        Lumen::HAL::FPlatformTime::Sleep( Remaining - SpinMargin );
        NowSeconds = Lumen::HAL::FPlatformTime::Seconds();
    }

    while ( NowSeconds < InDeadline )
    {
        Lumen::FThread::Yield();
        NowSeconds = Lumen::HAL::FPlatformTime::Seconds();
    }

    return NowSeconds;
}

/** @return Seconds one frame may take under the cap; 0 when uncapped. */
Lumen::Float64 BudgetFor ( const Lumen::UInt32 InMaxFrameRate ) noexcept
{
    return InMaxFrameRate > 0U ? 1.0 / static_cast<Lumen::Float64>( InMaxFrameRate ) : 0.0;
}

} // namespace

/**
 * Public
 */

Lumen::Runtime::Internal::FFrameLimiter::FFrameLimiter ( const Lumen::UInt32 InMaxFrameRate ) noexcept
    : MaxFrameRate( InMaxFrameRate ), FrameBudget( BudgetFor( InMaxFrameRate ) ),
      NextDeadline( Lumen::HAL::FPlatformTime::Seconds() )
{
    /* */
}

/* */

void Lumen::Runtime::Internal::FFrameLimiter::SetMaxFrameRate ( const Lumen::UInt32 InMaxFrameRate ) noexcept
{
    if ( InMaxFrameRate == MaxFrameRate )
    {
        return;
    }
    MaxFrameRate = InMaxFrameRate;
    FrameBudget  = BudgetFor( InMaxFrameRate );
    NextDeadline = Lumen::HAL::FPlatformTime::Seconds();
}

/* */

void Lumen::Runtime::Internal::FFrameLimiter::Wait () noexcept
{
    if ( FrameBudget <= 0.0 )
    {
        return;
    }
    NextDeadline += FrameBudget;
    if ( const Lumen::Float64 WokeAt = WaitUntil( NextDeadline ); WokeAt - NextDeadline > FrameBudget ) [[unlikely]]
    {
        NextDeadline = WokeAt;
    }
}

/* */

Lumen::Runtime::Internal::FEngineRuntimeLoop::FEngineRuntimeLoop ( Lumen::Runtime::FEngineBus &InBus,
                                                                   const Lumen::Runtime::FRuntimeConfig &InRuntimeConfig,
                                                                   const Lumen::UInt32 &InMaxFrameRate,
                                                                   Lumen::Runtime::FRuntimeLoopCounters &InOutCounters,
                                                                   Lumen::Bool &InOutExitRequested,
                                                                   Lumen::Bool &InOutInterrupted ) noexcept
    : Bus( InBus ), RuntimeConfig( InRuntimeConfig ), MaxFrameRate( InMaxFrameRate ), Limiter( InMaxFrameRate ),
      Counters( InOutCounters ), bExitRequested( InOutExitRequested ), bInterrupted( InOutInterrupted )
{
    /* */
}

/* */

Lumen::Runtime::FEngineRunSummary
Lumen::Runtime::Internal::FEngineRuntimeLoop::Run ( const TDelegateCallback<> &InAtFrameBoundary ) noexcept
{
    const Float64 StartSeconds = HAL::FPlatformTime::Seconds();
    Float64 PreviousSeconds    = StartSeconds;
    Float64 Accumulator        = 0.0;
    FEngineRunSummary Summary;

    /**
     * INFO: Engine Loop
     */

    while ( not bExitRequested )
    {

        /**
         * INFO: Dispatch signals and check for exit request
         */

        HAL::FPlatformSignal::Dispatch();
        if ( GRuntimeSignalExitRequested.load( std::memory_order_acquire ) )
        {
            bExitRequested = true;
            bInterrupted   = true;
        }

        if ( bExitRequested )
        {
            break;
        }

        /**
         * INFO: Wait for next frame
         */

        const Float64 NowSeconds   = HAL::FPlatformTime::Seconds();
        const Float64 TickSeconds  = NowSeconds - PreviousSeconds;
        const Float64 DeltaSeconds = Maths::Clamp( TickSeconds, 0.0, RuntimeConfig.MaxFrameTime );
        PreviousSeconds            = NowSeconds;
        Accumulator += DeltaSeconds;

        /**
         * INFO: The tick before this one is over only now, limiter included. The first pass closes none.
         */

        if ( Summary.FrameCount > 0ULL )
        {
            ++Counters.TickCount;
            Counters.ElapsedSeconds += TickSeconds;
            Counters.WorstTickSeconds = Maths::Max( Counters.WorstTickSeconds, TickSeconds );
        }

        /**
         * INFO: Fixed stepping itself lives inside FWorld::Tick (see
         *       modules/Runtime.md); the loop only keeps the sub-step
         *       remainder as the interpolation alpha. Accumulator and
         *       FixedStep are both non-negative (Start validates FixedStep
         *       > 0, DeltaSeconds is clamped >= 0), so truncation is floor.
         */
        const Float64 ElapsedSteps = static_cast<Float64>( static_cast<UInt64>( Accumulator / RuntimeConfig.FixedStep ) );
        Accumulator -= ElapsedSteps * RuntimeConfig.FixedStep;

        const FBusFrameTick Tick{ .DeltaSeconds = DeltaSeconds, .Alpha = Accumulator / RuntimeConfig.FixedStep };

        /**
         * INFO: Frame boundary: nothing is being dispatched, the composition may change.
         */

        if ( InAtFrameBoundary.Function != nullptr )
        {
            InAtFrameBoundary.Function( InAtFrameBoundary.Context );
        }

        /**
         * INFO: Publish frame tick
         */

        Bus.Publish( Topics::Frame::Input, Tick );
        Bus.Publish( Topics::Frame::Update, Tick );
        Bus.Publish( Topics::Frame::PreRender, Tick );

        ++Summary.FrameCount;
        if ( RuntimeConfig.MaxFrames != 0ULL and Summary.FrameCount >= RuntimeConfig.MaxFrames )
        {
            break;
        }

        /**
         * INFO: Wait for next frame; the cap is read here so a live change applies to this very wait.
         */

        Counters.BusySeconds += HAL::FPlatformTime::Seconds() - NowSeconds;
        Limiter.SetMaxFrameRate( MaxFrameRate );
        Limiter.Wait();
    }

    Summary.ElapsedSeconds = HAL::FPlatformTime::Seconds() - StartSeconds;
    Summary.bInterrupted   = bInterrupted;
    return Summary;
}

/* */

void Lumen::Runtime::Internal::FEngineRuntimeLoop::BindExitSignals () noexcept
{
    HAL::FPlatformSignal::Bind( HAL::ESystemSignal::Interrupt, &OnRuntimeExitSignal );
    HAL::FPlatformSignal::Bind( HAL::ESystemSignal::Terminate, &OnRuntimeExitSignal );
}

/* */

void Lumen::Runtime::Internal::FEngineRuntimeLoop::UnbindExitSignals () noexcept
{
    HAL::FPlatformSignal::Unbind( HAL::ESystemSignal::Interrupt );
    HAL::FPlatformSignal::Unbind( HAL::ESystemSignal::Terminate );
}

/* */

void Lumen::Runtime::Internal::FEngineRuntimeLoop::ResetExitSignal () noexcept
{
    GRuntimeSignalExitRequested.store( false, std::memory_order_release );
}

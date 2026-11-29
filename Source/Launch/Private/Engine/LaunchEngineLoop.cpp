/**
 * @file LaunchEngineLoop.cpp
 * @brief Launch::FLaunchEngineLoop implementation.
 */

#include <Engine/LaunchEngineConfig.hpp>
#include <Engine/LaunchEngineConfigParser.hpp>
#include <Engine/LaunchEngineLoop.hpp>
#include <Engine/LaunchFrameTiming.hpp>

#include <Core/CoreDefinitions.hpp>
#include <Meta/SerializeToJSON.hpp>

#include <Logging/Logger.hpp>

#include <HAL/PlatformSignal.hpp>
#include <HAL/PlatformTime.hpp>

#include <utility>

namespace Lumen
{

/**
 * Private
 */

namespace
{

    TAtomic<Bool> GExitRequested{ false };
    static_assert( TAtomic<Bool>::is_always_lock_free, "Lock-free atomics are required to be async-signal-safe." );

    LUMEN_LOG_DEFINE_CATEGORY( LogEngineLoop, "EngineLoop" );

    Launch::TLaunchResult<void> RunEngineState ( Launch::FInitState &State,
                                                 const Launch::FLaunchEngineConfig &Config,
                                                 Launch::FFrameClock &Clock,
                                                 const Bool bDumpGraph ) noexcept
    {
        LUMEN_TRY_EXPECT_ERROR( State.Modules.Reconcile() );
        if ( bDumpGraph )
        {
            LUMEN_LOG_DISPLAY( LogEngineLoop, "{}", State.Modules.DumpDOT() );
        }
        const auto [DeltaSeconds, FixedSteps, Alpha] = Clock.BeginFrame();

        for ( UInt32 Index = 0; Index < FixedSteps; ++Index )
        {
            State.Modules.FixedTick( Config.FixedStep );
        }
        State.Modules.Tick( DeltaSeconds, Alpha );
        return {};
    }

} // namespace

/**
 * Public
 */

Launch::TLaunchResult<Launch::FPreInitState> Launch::FLaunchEngineLoop::PreInit ( const FCommandLine &InCommandLine ) noexcept
{
    /** INFO: Initialize the clock epoch now so that no later measurement pays for its lazy initialization. */
    static_cast<void>( HAL::FPlatformTime::Seconds() );

    LUMEN_LOG_VERBOSE( LogEngineLoop, "Starting '{}' ({} arguments)", InCommandLine.GetProgramName(),
                       InCommandLine.GetArguments().size() );

    return ParseEngineConfig( InCommandLine )
        .Transform( [&InCommandLine] ( FLaunchEngineConfig &&InConfig ) noexcept -> FPreInitState
    {
        /** NOLINTNEXTLINE(hicpp-move-const-arg,performance-move-const-arg) */
        const FPreInitState PreInitState = { .CommandLine = InCommandLine, .Config = std::move( InConfig ) };

        LUMEN_LOG_DISPLAY( LogEngineLoop, "Launching engine with config:" LUMEN_NEWLINE "{}",
                           Meta::SerializeToJSON( PreInitState.Config ) );

        return PreInitState;
    } );
}

Launch::TLaunchResult<Launch::FInitState> Launch::FLaunchEngineLoop::Init ( FPreInitState &&InPreInitState ) noexcept
{
    /** NOLINTNEXTLINE(hicpp-move-const-arg,performance-move-const-arg) */
    const FPreInitState PreInitState = std::move( InPreInitState );

    FInitState State;
    State.Config = PreInitState.Config;

    LUMEN_LOG_INFO( LogEngineLoop, "Initializing engine modules..." );
    LUMEN_EXPECT( Started, State.Modules.StartAll( State.Config, PreInitState.CommandLine ) );
    LUMEN_LOG_INFO( LogEngineLoop, "{} module(s) started", State.Modules.Num() );

    return State;
}

Launch::TLaunchResult<Launch::FRunSummary> Launch::FLaunchEngineLoop::Run ( FInitState &&InInitState ) noexcept
{
    FInitState State = std::move( InInitState );

    const FLaunchEngineConfig &Config = State.Config;

    LUMEN_LOG_DISPLAY( LogEngineLoop, "Entering main loop..." );

    FFrameClock Clock( Config.FixedStep, Config.MaxFrameTime );
    FFrameLimiter Limiter( Config.MaxFPS );
    UInt64 FrameCount = 0;

    while ( true ) [[likely]]
    {
        /**
         * INFO: OS signal handlers only record a pending bit. Deliver the callbacks on the game
         *       thread once per frame so RequestExit() from SIGINT/SIGTERM is observed by the loop.
         */
        HAL::FPlatformSignal::Dispatch();

        if ( IsExitRequested() ) [[unlikely]]
        {
            break;
        }

        LUMEN_TRY_EXPECT_ERROR( RunEngineState( State, Config, Clock, Config.bModuleDump and FrameCount == 0ULL ) );

        ++FrameCount;
        if ( Config.MaxFrames != 0 and FrameCount >= Config.MaxFrames ) [[unlikely]]
        {
            break;
        }

        Limiter.Wait();
    }

    const FRunSummary RunSummary = {
        .FrameCount     = FrameCount,
        .ElapsedSeconds = Clock.ElapsedSeconds(),
        .bInterrupted   = IsExitRequested(),
    };

    LUMEN_LOG_INFO( LogEngineLoop, "Main loop exited." );
    LUMEN_LOG_DISPLAY( LogEngineLoop, "Run summary:" LUMEN_NEWLINE "{}", Meta::SerializeToJSON( RunSummary ) );
    return RunSummary;
}

Bool Launch::FLaunchEngineLoop::RequestExit () noexcept
{
    return GExitRequested.exchange( true, std::memory_order_acq_rel );
}

Bool Launch::FLaunchEngineLoop::IsExitRequested () noexcept
{
    return GExitRequested.load( std::memory_order_acquire );
}

void Launch::FLaunchEngineLoop::ResetExitRequest () noexcept
{
    GExitRequested.store( false, std::memory_order_release );
}

} // namespace Lumen

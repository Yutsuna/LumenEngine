/**
 * @file LaunchEngine.cpp
 * @brief Pre-launch setup and hand-off to the Runtime loop.
 */

#include <Core/CoreDefinitions.hpp>
#include <Logging/Logger.hpp>
#include <Meta/Reflection.hpp>

#include <Launch/LaunchEngine.hpp>
#include <Launch/LaunchEngineConfig.hpp>
#include <Launch/LaunchEngineProcessGuard.hpp>
#include <Launch/LaunchError.hpp>
#include <Launch/LaunchGameBootstrap.hpp>

#include <Engine/EngineRuntime.hpp>

/**
 * Public
 */

Lumen::Int32 Lumen::Launch::GuardedMain ( const Int32 Argc, const AnsiChar *Argv[] ) noexcept
{
    const FLaunchEngineProcessGuard ProcessGuard;

    /**
     * INFO: Parse the engine configuration from the command line.
     */

    TLaunchResult<Runtime::FEngineConfig> Parsed = EngineConfigFromCommandLine( Argc, Argv );

    if ( not Parsed ) [[unlikely]]
    {
        if ( Parsed.Error().Code != ELaunchErrorCode::HelpRequested )
        {
            LUMEN_LOG_ERROR( LaunchLog, "Launch failed: {}", Parsed.Error().Message );
        }
        return Parsed.Error().ToExitCode();
    }

    /**
     * INFO: Run the engine runtime; the registered game bootstrap appends its modules before Start.
     */

    Runtime::TRuntimeResult<Runtime::FEngineRunSummary> Ran = Runtime::Run( std::move( *Parsed ), GetGameBootstrap() );

    if ( not Ran ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LaunchLog, "Runtime failed during stage {}: {}", Lumen::Meta::EnumName( Ran.Error().Stage ),
                         Ran.Error().Message );
        return Ran.Error().ToExitCode();
    }

    const Float64 AverageFps = Ran->ElapsedSeconds > 0.0 ? static_cast<Float64>( Ran->FrameCount ) / Ran->ElapsedSeconds : 0.0;
    LUMEN_LOG_DISPLAY( LaunchLog, "Runtime finished: frames={}, elapsed={}s, fps={:.1f}, interrupted={}", Ran->FrameCount,
                       Ran->ElapsedSeconds, AverageFps, Ran->bInterrupted );

    return LUMEN_EXIT_SUCCESS;
}

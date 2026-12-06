/**
 * @file LaunchEngine.cpp
 * @brief Pre-launch setup and hand-off to the Runtime loop.
 */

#include "Launch/LaunchError.hpp"
#include <Launch/LaunchEngine.hpp>
#include <Launch/LaunchEngineConfig.hpp>
#include <Launch/LaunchEngineProcessGuard.hpp>

#include <Engine/EngineRuntime.hpp>
#include <Logging/Logger.hpp>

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
     * INFO: Run the engine runtime.
     */

    Runtime::TRuntimeResult<Runtime::FEngineRunSummary> Ran = Runtime::Run( std::move( *Parsed ) );

    if ( not Ran ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LaunchLog, "Runtime failed during stage {}: {}", static_cast<UInt32>( Ran.Error().Stage ),
                         Ran.Error().Message );
        return Ran.Error().ToExitCode();
    }

    return 0;
}

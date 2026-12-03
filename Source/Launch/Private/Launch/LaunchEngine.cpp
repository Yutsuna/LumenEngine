/**
 * @file LaunchEngine.cpp
 * @brief Implementation of the Lumen Engine's launch engine.
 */

#include <Launch/LaunchEngine.hpp>
#include <Launch/LaunchEngineProcessGuard.hpp>

/**
 * Public
 */

Lumen::Int32 Lumen::Launch::GuardedMain ( const Int32 Argc, const AnsiChar *Argv[] ) noexcept
{
    const FLaunchEngineProcessGuard ProcessGuard;
    const Int32 ExitCode = 0;

    ( void )Argc;
    ( void )Argv;

    return ExitCode;
}

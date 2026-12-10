/**
 * @file LaunchEngine.hpp
 * @brief Process entry point for engine and game executables.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <LaunchExport.hpp>

namespace Lumen
{

namespace Launch
{

    /**
     * @brief Guarded main function for the Lumen Engine.
     *        Initializes the engine and runs the main loop.
     *
     * @param Argc Number of command line arguments
     * @param Argv Array of command line arguments
     * @return Exit code
     */
    [[nodiscard]] LAUNCH_EXPORT Int32 GuardedMain ( Int32 Argc, const AnsiChar *Argv[] ) noexcept;

} // namespace Launch

} // namespace Lumen

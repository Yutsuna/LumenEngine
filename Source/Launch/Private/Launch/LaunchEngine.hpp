/**
 * @file LaunchEngine.hpp
 * @brief Launch engine for the Lumen Engine
 */

#pragma once

#include <Core/CoreTypes.hpp>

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
    Int32 GuardedMain ( Int32 Argc, const AnsiChar *Argv[] ) noexcept;

} // namespace Launch

} // namespace Lumen

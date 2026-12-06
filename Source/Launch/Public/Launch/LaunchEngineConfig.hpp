/**
 * @file LaunchEngineConfig.hpp
 * @brief Parsing of the global configuration consumed directly by Runtime.
 */

#pragma once

#include <Engine/EngineConfig.hpp>
#include <Launch/LaunchError.hpp>

#include <Filesystem/Path.hpp>

namespace Lumen
{

namespace Launch
{

    /** @brief Parse the Runtime configuration from a file. */
    [[nodiscard]] TLaunchResult<Runtime::FEngineConfig> EngineConfigFromFile ( const Filesystem::FPath &FilePath ) noexcept;

    /** @brief Parse the Runtime configuration from the command line. */
    [[nodiscard]] TLaunchResult<Runtime::FEngineConfig> EngineConfigFromCommandLine ( Int32 Argc,
                                                                                      const AnsiChar *Argv[] ) noexcept;

} // namespace Launch

} // namespace Lumen

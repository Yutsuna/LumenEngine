/**
 * @file LaunchEngineConfig.cpp
 * @brief Implementation of the FLaunchEngineConfig struct.
 */

#include <Launch/LaunchEngineConfig.hpp>

/**
 * Static
 */

Lumen::Launch::FLaunchEngineConfig Lumen::Launch::FLaunchEngineConfig::Default () noexcept
{
    return {};
}

/* */

Lumen::Launch::TLaunchResult<Lumen::Launch::FLaunchEngineConfig>
Lumen::Launch::FLaunchEngineConfig::FromFile ( const Filesystem::FPath &FilePath ) noexcept
{
    return LaunchFailure( ELaunchErrorCode::ConfigParseFailed, "FLaunchEngineConfig::FromFile is not yet implemented." );
}

/* */

Lumen::Launch::TLaunchResult<Lumen::Launch::FLaunchEngineConfig>
Lumen::Launch::FLaunchEngineConfig::FromCommandLine ( const Int32 Argc, const AnsiChar *Argv[] ) noexcept
{
    return LaunchFailure( ELaunchErrorCode::ConfigParseFailed, "FLaunchEngineConfig::FromCommandLine is not yet implemented." );
}

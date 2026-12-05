/**
 * @file LaunchEngineConfig.cpp
 * @brief Implementation of the FLaunchEngineConfig struct.
 */

#include <Launch/LaunchEngineConfig.hpp>
#include <Launch/LaunchError.hpp>

#include <Logging/Logger.hpp>
#include <Parser/Parser.hpp>

/**
 * Private
 */

namespace
{

Lumen::Launch::TLaunchResult<Lumen::Launch::FLaunchEngineConfig>
LaunchCommandHelp ( const Lumen::AnsiChar *const Program ) noexcept
{
    const Lumen::FString Help = Lumen::Parser::BuildCommandLineHelp( Lumen::Launch::FLaunchEngineConfig::Default() );

    LUMEN_LOG_DISPLAY( Lumen::Launch::LaunchLog, "Usage: %s [--Section.Field=Value ...] (bare --Section.Flag means true)\n\n",
                       Program );
    LUMEN_LOG_DISPLAY( Lumen::Launch::LaunchLog, "%s", Help.c_str() );
    return LaunchFailure( Lumen::Launch::ELaunchErrorCode::HelpRequested, "Command-line help printed to stdout." );
}

} // namespace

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
    try
    {
        FLaunchEngineConfig Config              = Default();
        const Parser::TParseResult<void> Result = Parser::FromFile( FilePath, Config );

        if ( Failed( Result ) )
        {
            return LaunchFailure( ELaunchErrorCode::ConfigParseFailed, Result.Error().Message );
        }
        return Config;
    }
    catch ( const std::bad_alloc & )
    {
        return LaunchFailure( ELaunchErrorCode::OutOfMemory, "Out of memory while parsing the configuration file." );
    }
}

/* */

Lumen::Launch::TLaunchResult<Lumen::Launch::FLaunchEngineConfig>
Lumen::Launch::FLaunchEngineConfig::FromCommandLine ( const Int32 Argc, const AnsiChar *Argv[] ) noexcept
{
    try
    {

        /**
         * INFO: parse every arguments in search for help flags
         */

        for ( Int32 Index = 1; Index < Argc; ++Index )
        {

            /**
             * INFO: Early exit if any help flag is found.
             */

            const FStringView Argument = ( Argv[Index] != nullptr ) ? FStringView( Argv[Index] ) : FStringView();
            if ( Argument == "--help" or Argument == "-h" )
            {
                return LaunchCommandHelp( Argv[0] );
            }
        }

        /**
         * INFO: Parse the configuration from the command line arguments
         */

        FLaunchEngineConfig Config              = Default();
        const Parser::TParseResult<void> Result = Parser::FromCommandLine( Argc, Argv, Config );
        if ( Failed( Result ) )
        {
            return LaunchFailure( ELaunchErrorCode::InvalidArgument, Result.Error().Message );
        }

        return Config;
    }

    catch ( const std::bad_alloc & )
    {
        return LaunchFailure( ELaunchErrorCode::OutOfMemory, "Out of memory while parsing the command line." );
    }
}

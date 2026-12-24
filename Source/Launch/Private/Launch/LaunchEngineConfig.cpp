/**
 * @file LaunchEngineConfig.cpp
 * @brief Command-line and file parsing for the Runtime configuration.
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

Lumen::Launch::TLaunchResult<Lumen::Runtime::FEngineConfig> LaunchCommandHelp ( const Lumen::AnsiChar *const Program ) noexcept
{
    const Lumen::FString Help = Lumen::Parser::BuildCommandLineHelp( Lumen::Runtime::FEngineConfig{} );

    LUMEN_LOG_DISPLAY( Lumen::Launch::LaunchLog, "Usage: {} [--Section.Field=Value ...] (bare --Section.Flag means true)\n",
                       Program );
    LUMEN_LOG_DISPLAY( Lumen::Launch::LaunchLog, "Parameters:\n{}", Help );
    return LaunchFailure( Lumen::Launch::ELaunchErrorCode::HelpRequested, "Command-line help printed to stdout." );
}

} // namespace

/**
 * Public
 */

Lumen::Launch::TLaunchResult<Lumen::Runtime::FEngineConfig>
Lumen::Launch::EngineConfigFromFile ( const Filesystem::FPath &FilePath ) noexcept
{
    try
    {
        Runtime::FEngineConfig Config;
        const Parser::TParseResult<void> Result = Parser::FromFile( FilePath, Config );

        LUMEN_LOG_INFO( Lumen::Launch::LaunchLog, "Parsing configuration file from {}", FilePath );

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

Lumen::Launch::TLaunchResult<Lumen::Runtime::FEngineConfig>
Lumen::Launch::EngineConfigFromCommandLine ( const Int32 Argc, const AnsiChar *Argv[] ) noexcept
{
    try
    {
        for ( Int32 Index = 1; Index < Argc; ++Index )
        {
            const FStringView Argument = ( Argv[Index] != nullptr ) ? FStringView( Argv[Index] ) : FStringView();
            if ( Argument == "--help" or Argument == "-h" or Argument == "--Help" )
            {
                return LaunchCommandHelp( Argv[0] );
            }
        }

        Runtime::FEngineConfig Config;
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

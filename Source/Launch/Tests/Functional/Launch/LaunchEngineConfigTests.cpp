/**
 * @file LaunchEngineConfigTests.cpp
 * @brief Functional tests for global engine configuration parsing.
 */

#include <Launch/LaunchEngineConfig.hpp>
#include <Parser/Parser.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

LUMEN_TEST( FEngineConfig_Default, ContainsRenderingAndRuntimeSections )
{
    const Runtime::FEngineConfig Config;
    LUMEN_CHECK_EQ( Config.RenderingConfig.WindowWidth, 1920U );
    LUMEN_CHECK_EQ( Config.RenderingConfig.WindowHeight, 1080U );
    LUMEN_CHECK_FALSE( Config.RuntimeConfig.bHeadless );
    LUMEN_CHECK_EQ( Config.RuntimeConfig.MaxFrames, 0ULL );
}

LUMEN_TEST( FEngineConfig_FromCommandLine, ParsesNestedRuntimeOptions )
{
    const AnsiChar *Argv[] = {
        "LumenGame",
        "--RenderingConfig.WindowWidth=1280",
        "--RenderingConfig.MaxFrameRate=0",
        "--RenderingConfig.Backend=OpenGL",
        "--RuntimeConfig.bHeadless",
        "--RuntimeConfig.MaxFrames=7",
        "--WindowConfig.Title=LumenTest",
        "--DebugConfig.DisplayLevel=4",
    };
    auto Parsed = Launch::EngineConfigFromCommandLine( 8, Argv );
    LUMEN_CHECK_HAS_VALUE( Parsed );
    LUMEN_CHECK_EQ( Parsed->RenderingConfig.WindowWidth, 1280U );
    LUMEN_CHECK_EQ( Parsed->RenderingConfig.MaxFrameRate, 0U );
    LUMEN_CHECK_EQ( Parsed->RenderingConfig.Backend, ERendererBackend::OpenGL );
    LUMEN_CHECK_TRUE( Parsed->RuntimeConfig.bHeadless );
    LUMEN_CHECK_EQ( Parsed->RuntimeConfig.MaxFrames, 7ULL );
    LUMEN_CHECK_EQ( Parsed->WindowConfig.Title, FString( "LumenTest" ) );
    LUMEN_CHECK_EQ( Parsed->DebugConfig.DisplayLevel, 4U );
    LUMEN_CHECK_EQ( Parsed->DebugConfig.SamplePeriod, 0.25 );
}

LUMEN_TEST( FEngineConfig_FromCommandLine, KeepsPluginSectionsAsParsed )
{
    const AnsiChar *Argv[] = { "LumenGame", "--PluginConfigs.DevConsole.HistoryLines=12" };
    auto Parsed            = Launch::EngineConfigFromCommandLine( 2, Argv );
    LUMEN_CHECK_HAS_VALUE( Parsed );
    const Parser::FParserValue *Lines = Parser::FindPath( Parsed->PluginConfigs, "DevConsole.HistoryLines" );
    LUMEN_CHECK_TRUE( Lines != nullptr );
    LUMEN_CHECK_EQ( Lines->Text, FString( "12" ) );
}

LUMEN_TEST( FEngineConfig_FromCommandLine, HelpIsSuccessfulEarlyExit )
{
    const AnsiChar *Argv[] = { "LumenGame", "--help" };
    auto Parsed            = Launch::EngineConfigFromCommandLine( 2, Argv );
    LUMEN_CHECK_HAS_ERROR( Parsed );
    LUMEN_CHECK_EQ( Parsed.Error().Code, Launch::ELaunchErrorCode::HelpRequested );
    LUMEN_CHECK_EQ( Parsed.Error().ToExitCode(), 0 );
}

LUMEN_TEST( FEngineConfig_FromCommandLine, InvalidValueOwnsItsDiagnostic )
{
    const AnsiChar *Argv[] = { "LumenGame", "--RenderingConfig.WindowWidth=invalid" };
    auto Parsed            = Launch::EngineConfigFromCommandLine( 2, Argv );
    LUMEN_CHECK_HAS_ERROR( Parsed );
    LUMEN_CHECK_EQ( Parsed.Error().Code, Launch::ELaunchErrorCode::InvalidArgument );
    LUMEN_CHECK_FALSE( Parsed.Error().Message.empty() );
}

} // namespace Lumen

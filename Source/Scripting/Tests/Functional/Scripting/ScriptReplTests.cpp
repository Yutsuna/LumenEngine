/**
 * @file ScriptReplTests.cpp
 * @brief The `lua` and `run` console commands against the real Lua language: the console's own context, values, files and Tab.
 */

#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>

#include <ScriptingModule.hpp>

#include <Parser/ParserPath.hpp>
#include <Tests/UnitTest.hpp>

#include "ScriptingTestModules.hpp"
#include "TestProvider.hpp"

namespace Lumen
{

namespace
{

    using Tests::FConsoleStub;
    using Tests::FProviderModule;

    [[nodiscard]] Bool Contains ( const FString &InText, const FStringView InPart ) noexcept
    {
        return InText.find( InPart ) != FString::npos;
    }

    [[nodiscard]] Bool Has ( const TVector<FString> &InTexts, const FStringView InText ) noexcept
    {
        for ( const FString &Text : InTexts )
        {
            if ( Text == InText )
            {
                return true;
            }
        }
        return false;
    }

    /** @brief The provider, a console stub and an engine API to call, started in the order the engine starts them. */
    struct FReplFixture
    {
        FReplFixture ()
        {
            Config.PluginConfigs = Parser::FParserValue::MakeObject();
            LUMEN_CHECK_HAS_VALUE( Console.OnStart() );
            Scripting = MakeUnique<Scripting::FScriptingModule>( Bus, Config );
            LUMEN_CHECK_HAS_VALUE( Scripting->OnStart() );
            LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );
        }

        ~FReplFixture ()
        {
            Provider.OnStop();
            Scripting->OnStop();
            Console.OnStop();
        }

        Runtime::FEngineBus Bus;
        Runtime::FEngineConfig Config;
        FConsoleStub Console{ Bus };
        TUniquePtr<Scripting::FScriptingModule> Scripting;
        FProviderModule Provider{ Bus };
    };

} // namespace

LUMEN_TEST( ScriptRepl, AnExpressionPrintsItsValueAndAStatementNothing )
{
    FReplFixture Fixture;
    LUMEN_CHECK_TRUE( Fixture.Console.Has( "lua" ) );
    LUMEN_CHECK_TRUE( Fixture.Console.Has( "run" ) );

    const auto Sum = Fixture.Console.RunValue( "lua", { "1 + 2" } );
    LUMEN_CHECK_HAS_VALUE( Sum );
    LUMEN_CHECK_TRUE( Sum->Kind == Parser::EValueKind::Integer );
    LUMEN_CHECK_EQ( Sum->Magnitude, 3ULL );

    const auto Text = Fixture.Console.RunValue( "lua", { "'ab' .. 'c'" } );
    LUMEN_CHECK_HAS_VALUE( Text );
    LUMEN_CHECK_EQ( Text->Text, FString( "abc" ) );

    /** NOTE: A statement is not an expression: it runs, and the console has nothing to print. */
    const auto Statement = Fixture.Console.RunValue( "lua", { "Answer = 21" } );
    LUMEN_CHECK_HAS_VALUE( Statement );
    LUMEN_CHECK_TRUE( Statement->Kind == Parser::EValueKind::String );
    LUMEN_CHECK_TRUE( Statement->Text.empty() );
}

LUMEN_TEST( ScriptRepl, TheConsoleContextKeepsWhatALineDefined )
{
    FReplFixture Fixture;
    LUMEN_CHECK_HAS_VALUE( Fixture.Console.RunValue( "lua", { "Answer = 21" } ) );

    const auto Doubled = Fixture.Console.RunValue( "lua", { "Answer * 2" } );
    LUMEN_CHECK_HAS_VALUE( Doubled );
    LUMEN_CHECK_EQ( Doubled->Magnitude, 42ULL );
}

LUMEN_TEST( ScriptRepl, SeveralValuesComeBackAsAnArray )
{
    FReplFixture Fixture;

    const auto Pair = Fixture.Console.RunValue( "lua", { "return 1, 'two'" } );
    LUMEN_CHECK_HAS_VALUE( Pair );
    LUMEN_CHECK_TRUE( Pair->Kind == Parser::EValueKind::Array );
    LUMEN_CHECK_EQ( Pair->Items.size(), 2ULL );
}

LUMEN_TEST( ScriptRepl, ASyntaxErrorIsTheOneOfTheStatementsAndARuntimeErrorRunsOnce )
{
    FReplFixture Fixture;

    const auto Broken = Fixture.Console.RunValue( "lua", { "x = = 1" } );
    LUMEN_CHECK_HAS_ERROR( Broken );
    LUMEN_CHECK_TRUE( Contains( Broken.Error().Message, "x = = 1" ) or Contains( Broken.Error().Message, "console" ) );

    /** NOTE: `return <text>` is tried first only to see whether it compiles: a failing call must not run twice. */
    LUMEN_CHECK_HAS_VALUE( Fixture.Console.RunValue( "lua", { "Count = 0" } ) );
    const auto Failing = Fixture.Console.RunValue( "lua", { "(function () Count = Count + 1 error('boom') end)()" } );
    LUMEN_CHECK_HAS_ERROR( Failing );
    LUMEN_CHECK_TRUE( Contains( Failing.Error().Message, "boom" ) );
    const auto Count = Fixture.Console.RunValue( "lua", { "Count" } );
    LUMEN_CHECK_HAS_VALUE( Count );
    LUMEN_CHECK_EQ( Count->Magnitude, 1ULL );
}

LUMEN_TEST( ScriptRepl, TheConsoleContextMayCallTheWholeApi )
{
    FReplFixture Fixture;

    const auto Doubled = Fixture.Console.RunValue( "lua", { "Lumen.Tests.Double{ Value = 4 }.Doubled" } );
    LUMEN_CHECK_HAS_VALUE( Doubled );
    LUMEN_CHECK_EQ( Doubled->Magnitude, 8ULL );
    LUMEN_CHECK_EQ( Fixture.Provider.LastCaller, FString( "Console" ) );
}

LUMEN_TEST( ScriptRepl, TheInputModeNamesTheLanguage )
{
    FReplFixture Fixture;
    LUMEN_CHECK_EQ( Fixture.Console.PromptOf( "lua" ), FString( "lua>" ) );
}

LUMEN_TEST( ScriptRepl, RunExecutesAFileOfTheLanguageAndRefusesAnother )
{
    FReplFixture Fixture;

    const Filesystem::FPath Directory = Filesystem::GetExecutableDirectory().ValueOr( Filesystem::FPath() );
    const Filesystem::FPath Script    = Directory / "ScriptReplTests.lua";
    LUMEN_CHECK_TRUE(
        static_cast<Bool>( Filesystem::FFile::WriteAllText( Filesystem::GetDefaultFileSystem(), Script, "FromFile = 7" ) ) );

    const auto Ran = Fixture.Console.Run( "run", { Script.ToString() } );
    LUMEN_CHECK_HAS_VALUE( Ran );
    LUMEN_CHECK_TRUE( Contains( *Ran, "ran" ) );

    const auto Seen = Fixture.Console.RunValue( "lua", { "FromFile" } );
    LUMEN_CHECK_HAS_VALUE( Seen );
    LUMEN_CHECK_EQ( Seen->Magnitude, 7ULL );

    const auto Foreign = Fixture.Console.Run( "run", { "script.unknownlanguage" } );
    LUMEN_CHECK_HAS_ERROR( Foreign );
    LUMEN_CHECK_TRUE( Foreign.Error().Code == Script::EScriptErrorCode::UnknownName );

    const auto Missing = Fixture.Console.Run( "run", { ( Directory / "NoSuchScript.lua" ).ToString() } );
    LUMEN_CHECK_HAS_ERROR( Missing );
    LUMEN_CHECK_TRUE( Missing.Error().Code == Script::EScriptErrorCode::Unavailable );

    LUMEN_CHECK_HAS_ERROR( Fixture.Console.Run( "run" ) );
}

LUMEN_TEST( ScriptRepl, TabCompletesTheApiRootNamespacesAndFunctions )
{
    FReplFixture Fixture;

    LUMEN_CHECK_TRUE( Has( Fixture.Console.CompleteOf( "lua", "Lum" ), "Lumen" ) );
    LUMEN_CHECK_TRUE( Has( Fixture.Console.CompleteOf( "lua", "x = Lumen.Te" ), "x = Lumen.Tests" ) );
    LUMEN_CHECK_TRUE( Has( Fixture.Console.CompleteOf( "lua", "Lumen.tests.Do" ), "Lumen.Tests.Double" ) );
    LUMEN_CHECK_TRUE( Fixture.Console.CompleteOf( "lua", "Lumen.Tests.Zzz" ).empty() );
    LUMEN_CHECK_TRUE( Fixture.Console.CompleteOf( "lua", "print(" ).empty() );
    LUMEN_CHECK_TRUE( Fixture.Console.CompleteOf( "lua", "Other.Te" ).empty() );
}

} // namespace Lumen

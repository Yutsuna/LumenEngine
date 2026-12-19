/**
 * @file ScriptReplTests.cpp
 * @brief The REPL services against real Lua: values, persistent state, files, prompt and completion.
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

    struct FReplFixture
    {
        FReplFixture ()
        {
            Config.PluginConfigs = Parser::FParserValue::MakeObject();
            Scripting            = MakeUnique<Scripting::FScriptingModule>( Bus, Config );
            LUMEN_CHECK_HAS_VALUE( Scripting->OnStart() );
            LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );
        }

        ~FReplFixture ()
        {
            Provider.OnStop();
            Scripting->OnStop();
        }

        [[nodiscard]] Scripting::FScriptExecuteResult Evaluate ( const FStringView InSource )
        {
            auto Transport =
                Bus.Request( Topics::Scripting::Execute,
                             Scripting::FScriptExecuteRequest{
                                 .Mod = {}, .Source = FString( InSource ), .ChunkName = "console", .bAsExpression = true } );
            LUMEN_CHECK_HAS_VALUE( Transport );
            return Transport ? std::move( *Transport ) : Scripting::FScriptExecuteReply{};
        }

        [[nodiscard]] Script::TScriptResult<Script::FValue> RunValue ( const FStringView InSource )
        {
            auto Reply = Evaluate( InSource );
            if ( not Reply )
            {
                return MakeUnexpected( std::move( Reply ).Error() );
            }
            if ( Reply->Values.empty() )
            {
                return Script::FValue::MakeString( {} );
            }
            if ( Reply->Values.size() == 1ULL )
            {
                return std::move( Reply->Values.front() );
            }
            Script::FValue Array = Script::FValue::MakeArray();
            Array.Items          = std::move( Reply->Values );
            return Array;
        }

        Runtime::FEngineBus Bus;
        Runtime::FEngineConfig Config;
        TUniquePtr<Scripting::FScriptingModule> Scripting;
        FProviderModule Provider{ Bus };
    };

} // namespace

LUMEN_TEST( ScriptRepl, AnExpressionReturnsItsValueAndAStatementNothing )
{
    FReplFixture Fixture;

    const auto Sum = Fixture.RunValue( "1 + 2" );
    LUMEN_CHECK_HAS_VALUE( Sum );
    LUMEN_CHECK_TRUE( Sum->Kind == Parser::EValueKind::Integer );
    LUMEN_CHECK_EQ( Sum->Magnitude, 3ULL );

    const auto Text = Fixture.RunValue( "'ab' .. 'c'" );
    LUMEN_CHECK_HAS_VALUE( Text );
    LUMEN_CHECK_EQ( Text->Text, FString( "abc" ) );

    const auto Statement = Fixture.RunValue( "Answer = 21" );
    LUMEN_CHECK_HAS_VALUE( Statement );
    LUMEN_CHECK_TRUE( Statement->Text.empty() );
}

LUMEN_TEST( ScriptRepl, TheConsoleContextKeepsWhatALineDefined )
{
    FReplFixture Fixture;
    LUMEN_CHECK_HAS_VALUE( Fixture.Evaluate( "Answer = 21" ) );

    const auto Doubled = Fixture.RunValue( "Answer * 2" );
    LUMEN_CHECK_HAS_VALUE( Doubled );
    LUMEN_CHECK_EQ( Doubled->Magnitude, 42ULL );
}

LUMEN_TEST( ScriptRepl, SeveralValuesComeBackInOrder )
{
    FReplFixture Fixture;

    const auto Pair = Fixture.Evaluate( "return 1, 'two'" );
    LUMEN_CHECK_HAS_VALUE( Pair );
    LUMEN_CHECK_EQ( Pair->Values.size(), 2ULL );
    LUMEN_CHECK_EQ( Pair->Values[0].Magnitude, 1ULL );
    LUMEN_CHECK_EQ( Pair->Values[1].Text, FString( "two" ) );
}

LUMEN_TEST( ScriptRepl, ASyntaxErrorIsTheOneOfTheStatementsAndARuntimeErrorRunsOnce )
{
    FReplFixture Fixture;

    const auto Broken = Fixture.Evaluate( "x = = 1" );
    LUMEN_CHECK_HAS_ERROR( Broken );
    LUMEN_CHECK_TRUE( Contains( Broken.Error().Message, "x = = 1" ) or Contains( Broken.Error().Message, "console" ) );

    LUMEN_CHECK_HAS_VALUE( Fixture.Evaluate( "Count = 0" ) );
    const auto Failing = Fixture.Evaluate( "(function () Count = Count + 1 error('boom') end)()" );
    LUMEN_CHECK_HAS_ERROR( Failing );
    LUMEN_CHECK_TRUE( Contains( Failing.Error().Message, "boom" ) );
    const auto Count = Fixture.RunValue( "Count" );
    LUMEN_CHECK_HAS_VALUE( Count );
    LUMEN_CHECK_EQ( Count->Magnitude, 1ULL );
}

LUMEN_TEST( ScriptRepl, TheConsoleContextMayCallTheWholeApi )
{
    FReplFixture Fixture;

    const auto Doubled = Fixture.RunValue( "Lumen.Tests.Double{ Value = 4 }.Doubled" );
    LUMEN_CHECK_HAS_VALUE( Doubled );
    LUMEN_CHECK_EQ( Doubled->Magnitude, 8ULL );
    LUMEN_CHECK_EQ( Fixture.Provider.LastCaller, FString( "Console" ) );
}

LUMEN_TEST( ScriptRepl, ThePromptNamesTheLanguage )
{
    FReplFixture Fixture;
    const auto Prompt = Fixture.Bus.Request( Topics::Scripting::GetPrompt, Scripting::FScriptEmptyQuery{} );
    LUMEN_CHECK_HAS_VALUE( Prompt );
    LUMEN_CHECK_EQ( Prompt->Text, FString( "lua>" ) );
}

LUMEN_TEST( ScriptRepl, RunFileExecutesTheTargetLanguageAndRefusesAnother )
{
    FReplFixture Fixture;

    const Filesystem::FPath Directory = Filesystem::GetExecutableDirectory().ValueOr( Filesystem::FPath() );
    const Filesystem::FPath Script    = Directory / "ScriptReplTests.lua";
    LUMEN_CHECK_TRUE(
        static_cast<Bool>( Filesystem::FFile::WriteAllText( Filesystem::GetDefaultFileSystem(), Script, "FromFile = 7" ) ) );

    const auto Ran = Fixture.Bus.Request( Topics::Scripting::RunFile,
                                          Scripting::FScriptRunFileRequest{ .Mod = {}, .File = Script.ToString() } );
    LUMEN_CHECK_HAS_VALUE( Ran );
    LUMEN_CHECK_HAS_VALUE( *Ran );

    const auto Seen = Fixture.RunValue( "FromFile" );
    LUMEN_CHECK_HAS_VALUE( Seen );
    LUMEN_CHECK_EQ( Seen->Magnitude, 7ULL );

    const auto Foreign = Fixture.Bus.Request( Topics::Scripting::RunFile,
                                              Scripting::FScriptRunFileRequest{ .Mod = {}, .File = "script.unknownlanguage" } );
    LUMEN_CHECK_HAS_VALUE( Foreign );
    LUMEN_CHECK_HAS_ERROR( *Foreign );
    LUMEN_CHECK_TRUE( Foreign->Error().Code == Script::EScriptErrorCode::UnknownName );

    const auto Missing = Fixture.Bus.Request(
        Topics::Scripting::RunFile,
        Scripting::FScriptRunFileRequest{ .Mod = {}, .File = ( Directory / "NoSuchScript.lua" ).ToString() } );
    LUMEN_CHECK_HAS_VALUE( Missing );
    LUMEN_CHECK_HAS_ERROR( *Missing );
    LUMEN_CHECK_TRUE( Missing->Error().Code == Script::EScriptErrorCode::Unavailable );

    const auto Empty = Fixture.Bus.Request( Topics::Scripting::RunFile, Scripting::FScriptRunFileRequest{} );
    LUMEN_CHECK_HAS_VALUE( Empty );
    LUMEN_CHECK_HAS_ERROR( *Empty );
    LUMEN_CHECK_HAS_VALUE( Filesystem::GetDefaultFileSystem().DeleteFile( Script ) );
}

LUMEN_TEST( ScriptRepl, TabCompletesTheApiRootNamespacesAndFunctions )
{
    FReplFixture Fixture;

    LUMEN_CHECK_TRUE(
        Has( Fixture.Bus.Request( Topics::Scripting::Complete, FString( "Lum" ) ).ValueOr( TVector<FString>{} ), "Lumen" ) );
    LUMEN_CHECK_TRUE(
        Has( Fixture.Bus.Request( Topics::Scripting::Complete, FString( "x = Lumen.Te" ) ).ValueOr( TVector<FString>{} ),
             "x = Lumen.Tests" ) );
    LUMEN_CHECK_TRUE(
        Has( Fixture.Bus.Request( Topics::Scripting::Complete, FString( "Lumen.tests.Do" ) ).ValueOr( TVector<FString>{} ),
             "Lumen.Tests.Double" ) );
    LUMEN_CHECK_TRUE(
        Fixture.Bus.Request( Topics::Scripting::Complete, FString( "Lumen.Tests.Zzz" ) ).ValueOr( TVector<FString>{} ).empty() );
    LUMEN_CHECK_TRUE(
        Fixture.Bus.Request( Topics::Scripting::Complete, FString( "print(" ) ).ValueOr( TVector<FString>{} ).empty() );
    LUMEN_CHECK_TRUE(
        Fixture.Bus.Request( Topics::Scripting::Complete, FString( "Other.Te" ) ).ValueOr( TVector<FString>{} ).empty() );
}

} // namespace Lumen

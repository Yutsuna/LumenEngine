/**
 * @file LuaContextTests.cpp
 * @brief A Lua context on its own: chunks, hooks, errors, budgets, the sandbox and `require`.
 */

#include "LuaTestSupport.hpp"

namespace Lumen
{

LUMEN_TEST( LuaContext, AChunkReturnsItsValuesAsScriptValues )
{
    Tests::FLuaFixture Fixture;
    Fixture.Make();

    const TVector<Script::FValue> Values = Fixture.Run( "return 41 + 1, 'ok', 2.5, true, nil, { 1, 2, 3 }, { Name = 'x' }, 3.0" );
    LUMEN_CHECK_EQ( Values.size(), 8ULL );
    LUMEN_CHECK_TRUE( Tests::IsInteger( Values[0], 42 ) );
    LUMEN_CHECK_TRUE( Values[1].Kind == Parser::EValueKind::String and Values[1].Text == "ok" );
    LUMEN_CHECK_TRUE( Values[2].Kind == Parser::EValueKind::Float and Values[2].Real == 2.5 );
    LUMEN_CHECK_TRUE( Values[3].Kind == Parser::EValueKind::Bool and Values[3].bBoolean );
    LUMEN_CHECK_TRUE( Values[4].Kind == Parser::EValueKind::Null );
    LUMEN_CHECK_TRUE( Values[5].Kind == Parser::EValueKind::Array and Values[5].Items.size() == 3ULL );
    LUMEN_CHECK_TRUE( Values[6].Kind == Parser::EValueKind::Object and Values[6].Find( "Name" ) != nullptr );

    /** NOTE: A float that holds a whole number is a count to the engine. */
    LUMEN_CHECK_TRUE( Tests::IsInteger( Values[7], 3 ) );
}

LUMEN_TEST( LuaContext, EvaluateGivesTheValueOfAnExpressionAndRunsStatementsOtherwise )
{
    Tests::FLuaFixture Fixture;
    Scripting::IScriptContext &Context = Fixture.Make();

    const auto Sum = Context.Evaluate( "20 + 22", "console" );
    LUMEN_CHECK_HAS_VALUE( Sum );
    LUMEN_CHECK_EQ( Sum->size(), 1ULL );
    LUMEN_CHECK_TRUE( Tests::IsInteger( Sum->front(), 42 ) );

    /** NOTE: Not an expression: the same text Execute would run, with nothing to give back. */
    const auto Statement = Context.Evaluate( "Seen = 5", "console" );
    LUMEN_CHECK_HAS_VALUE( Statement );
    LUMEN_CHECK_TRUE( Statement->empty() );
    const auto Read = Context.Evaluate( "Seen", "console" );
    LUMEN_CHECK_HAS_VALUE( Read );
    LUMEN_CHECK_TRUE( Tests::IsInteger( Read->front(), 5 ) );

    /** NOTE: Statements that return keep their values, and several values stay several. */
    const auto Returned = Context.Evaluate( "return 1, 2", "console" );
    LUMEN_CHECK_HAS_VALUE( Returned );
    LUMEN_CHECK_EQ( Returned->size(), 2ULL );
}

LUMEN_TEST( LuaContext, EvaluateReportsTheSyntaxErrorOfTheTextNotOfTheWrappedExpression )
{
    Tests::FLuaFixture Fixture;
    Scripting::IScriptContext &Context = Fixture.Make();

    const auto Broken = Context.Evaluate( "x = = 1", "console" );
    LUMEN_CHECK_HAS_ERROR( Broken );
    LUMEN_CHECK_TRUE( Broken.Error().Message.find( "return" ) == FString::npos );

    /** NOTE: The expression that compiles runs once: a failing call is not tried again as a statement. */
    LUMEN_CHECK_HAS_VALUE( Context.Evaluate( "Calls = 0", "console" ) );
    LUMEN_CHECK_HAS_ERROR( Context.Evaluate( "(function () Calls = Calls + 1 error('no') end)()", "console" ) );
    const auto Calls = Context.Evaluate( "Calls", "console" );
    LUMEN_CHECK_HAS_VALUE( Calls );
    LUMEN_CHECK_TRUE( Tests::IsInteger( Calls->front(), 1 ) );
}

LUMEN_TEST( LuaContext, NegativeAndLargeIntegersKeepTheirValue )
{
    Tests::FLuaFixture Fixture;
    Fixture.Make();

    const TVector<Script::FValue> Values = Fixture.Run( "return -7, math.maxinteger, math.mininteger" );
    LUMEN_CHECK_EQ( Values.size(), 3ULL );
    LUMEN_CHECK_TRUE( Tests::IsInteger( Values[0], -7 ) );
    LUMEN_CHECK_TRUE( Values[1].Kind == Parser::EValueKind::Integer and not Values[1].bNegative and
                      Values[1].Magnitude == 9223372036854775807ULL );
    LUMEN_CHECK_TRUE( Values[2].Kind == Parser::EValueKind::Integer and Values[2].bNegative and
                      Values[2].Magnitude == 9223372036854775808ULL );
}

LUMEN_TEST( LuaContext, GlobalsLiveInTheirContextOnly )
{
    Tests::FLuaFixture First;
    Tests::FLuaFixture Second;
    First.Make();
    Second.Make();

    LUMEN_CHECK_EQ( First.Run( "Shared = 5 return Shared" ).size(), 1ULL );
    const TVector<Script::FValue> Other = Second.Run( "return Shared" );
    LUMEN_CHECK_EQ( Other.size(), 1ULL );
    LUMEN_CHECK_TRUE( Other[0].Kind == Parser::EValueKind::Null );
}

LUMEN_TEST( LuaContext, ASyntaxErrorIsReportedWithItsPosition )
{
    Tests::FLuaFixture Fixture;
    Fixture.Make();

    const auto Result = Fixture.Context->Execute( "local x = ", "broken.lua" );
    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_TRUE( Result.Error().Message.find( "syntax error" ) != FString::npos );
    LUMEN_CHECK_TRUE( Result.Error().Message.find( "broken.lua" ) != FString::npos );
}

LUMEN_TEST( LuaContext, ARuntimeErrorCarriesItsMessageAndATraceback )
{
    Tests::FLuaFixture Fixture;
    Fixture.Make();

    const auto Result = Fixture.Context->Execute( "local function Inner () error( 'boom' ) end\nInner()", "fails.lua" );
    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_TRUE( Result.Error().Code == Script::EScriptErrorCode::RuntimeError );
    LUMEN_CHECK_TRUE( Result.Error().Message.find( "boom" ) != FString::npos );
    LUMEN_CHECK_TRUE( Result.Error().Message.find( "fails.lua:1" ) != FString::npos );
    LUMEN_CHECK_TRUE( Result.Error().Message.find( "stack traceback" ) != FString::npos );

    /** The context survives its own failure. */
    LUMEN_CHECK_EQ( Fixture.Run( "return 1" ).size(), 1ULL );
}

LUMEN_TEST( LuaContext, ARaisedTableIsAnErrorNotACrash )
{
    Tests::FLuaFixture Fixture;
    Fixture.Make();

    const auto Result = Fixture.Context->Execute( "error( { Reason = 'x' } )", "table.lua" );
    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_TRUE( Result.Error().Code == Script::EScriptErrorCode::RuntimeError );
}

LUMEN_TEST( LuaContext, PrintGoesToTheOutputOfTheLanguage )
{
    Tests::FLuaFixture Fixture;
    Fixture.Make();

    Fixture.Run( "print( 'a', 1, nil, true )\nprint()" );
    LUMEN_CHECK_EQ( Fixture.Printed.size(), 2ULL );
    LUMEN_CHECK_EQ( Fixture.Printed[0], FString( "Test: a\t1\tnil\ttrue" ) );
    LUMEN_CHECK_EQ( Fixture.Printed[1], FString( "Test: " ) );
}

LUMEN_TEST( LuaContext, HooksAreFunctionsTheScriptDefines )
{
    Tests::FLuaFixture Fixture;
    Fixture.Make();
    Fixture.Run( "function OnLoad () return 7 end\nfunction OnUpdate ( Delta ) return Delta * 2 end\nfunction Broken () error( "
                 "'hook failed' ) end\nValue = 3" );

    LUMEN_CHECK_TRUE( Fixture.Context->HasHook( "OnLoad" ) );
    LUMEN_CHECK_TRUE( Fixture.Context->HasHook( "OnUpdate" ) );
    LUMEN_CHECK_FALSE( Fixture.Context->HasHook( "OnUnload" ) );
    LUMEN_CHECK_FALSE( Fixture.Context->HasHook( "Value" ) );

    const auto Loaded = Fixture.Context->CallHook( "OnLoad", {} );
    LUMEN_CHECK_HAS_VALUE( Loaded );
    LUMEN_CHECK_TRUE( Tests::IsInteger( *Loaded, 7 ) );

    const TArray<Script::FValue, 1U> Arguments{ Script::FValue::MakeInteger( 21ULL, false ) };
    const auto Updated = Fixture.Context->CallHook( "OnUpdate", Arguments );
    LUMEN_CHECK_HAS_VALUE( Updated );
    LUMEN_CHECK_TRUE( Tests::IsInteger( *Updated, 42 ) );

    const auto Missing = Fixture.Context->CallHook( "OnUnload", {} );
    LUMEN_CHECK_HAS_ERROR( Missing );
    LUMEN_CHECK_TRUE( Missing.Error().Code == Script::EScriptErrorCode::UnknownName );

    const auto Failed = Fixture.Context->CallHook( "Broken", {} );
    LUMEN_CHECK_HAS_ERROR( Failed );
    LUMEN_CHECK_TRUE( Failed.Error().Message.find( "hook failed" ) != FString::npos );
}

LUMEN_TEST( LuaContext, AHookIsFoundEvenWhenTheGlobalTableHasAMetatable )
{
    Tests::FLuaFixture Fixture;
    Fixture.Make();
    Fixture.Run( "setmetatable( _G, { __index = function () error( 'no globals' ) end } )\nfunction OnLoad () end" );

    LUMEN_CHECK_TRUE( Fixture.Context->HasHook( "OnLoad" ) );
    LUMEN_CHECK_FALSE( Fixture.Context->HasHook( "OnUpdate" ) );
}

LUMEN_TEST( LuaContext, AnInfiniteLoopEndsInBudgetExceededAndTheContextSurvives )
{
    Tests::FLuaFixture Fixture;
    Fixture.Make( 200000ULL );

    const auto Result = Fixture.Context->Execute( "while true do end", "loop.lua" );
    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_TRUE( Result.Error().Code == Script::EScriptErrorCode::BudgetExceeded );

    /** The budget is per call: the next call starts fresh. */
    LUMEN_CHECK_EQ( Fixture.Run( "return 1" ).size(), 1ULL );
}

LUMEN_TEST( LuaContext, ACallThatCatchesTheBudgetErrorCannotLoopForever )
{
    Tests::FLuaFixture Fixture;
    Fixture.Make( 200000ULL );

    const auto Result = Fixture.Context->Execute( "while true do pcall( function () while true do end end ) end", "swallow.lua" );
    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_TRUE( Result.Error().Code == Script::EScriptErrorCode::BudgetExceeded );
}

LUMEN_TEST( LuaContext, ACoroutineIsHeldToTheSameBudget )
{
    Tests::FLuaFixture Fixture;
    Fixture.Make( 200000ULL );

    const auto Result = Fixture.Context->Execute(
        "local Thread = coroutine.wrap( function () while true do end end )\nwhile true do Thread() end", "co.lua" );
    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_TRUE( Result.Error().Code == Script::EScriptErrorCode::BudgetExceeded );
}

LUMEN_TEST( LuaContext, AHookIsHeldToTheBudgetToo )
{
    Tests::FLuaFixture Fixture;
    Fixture.Make( 200000ULL );
    Fixture.Run( "function Spin () while true do end end" );

    const auto Result = Fixture.Context->CallHook( "Spin", {} );
    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_TRUE( Result.Error().Code == Script::EScriptErrorCode::BudgetExceeded );
}

LUMEN_TEST( LuaContext, MemoryPastTheBudgetEndsInBudgetExceeded )
{
    Tests::FLuaFixture Fixture;
    Fixture.Make( 0ULL, 1024ULL * 1024ULL );

    const auto Result =
        Fixture.Context->Execute( "local Items = {}\nfor Index = 1, 100000000 do Items[Index] = { Index } end", "memory.lua" );
    LUMEN_CHECK_HAS_ERROR( Result );
    LUMEN_CHECK_TRUE( Result.Error().Code == Script::EScriptErrorCode::BudgetExceeded );

    /** What the failed call allocated is garbage once it unwinds. */
    Fixture.Run( "collectgarbage()" );
    LUMEN_CHECK_EQ( Fixture.Run( "return 1" ).size(), 1ULL );
}

LUMEN_TEST( LuaContext, TheSandboxOffersNoFilesProcessesOrDebugging )
{
    Tests::FLuaFixture Fixture;
    Fixture.Make();

    const TVector<Script::FValue> Values = Fixture.Run( "return io, os, debug, package, dofile, loadfile, string.dump" );
    LUMEN_CHECK_EQ( Values.size(), 7ULL );
    for ( const Script::FValue &Value : Values )
    {
        LUMEN_CHECK_TRUE( Value.Kind == Parser::EValueKind::Null );
    }

    const TVector<Script::FValue> Libraries = Fixture.Run(
        "return type( string.format ), type( table.sort ), type( math.floor ), type( utf8.char ), type( coroutine.create )" );
    for ( const Script::FValue &Value : Libraries )
    {
        LUMEN_CHECK_EQ( Value.Text, FString( "function" ) );
    }
}

LUMEN_TEST( LuaContext, LoadAcceptsTextChunksOnly )
{
    Tests::FLuaFixture Fixture;
    Fixture.Make();

    const TVector<Script::FValue> Values =
        Fixture.Run( "local Chunk = load( 'return 5' )\nlocal Environment = { Value = 9 }\nlocal Scoped = load( 'return Value', "
                     "'scoped', 't', Environment )\nlocal Bad, Message = load( 'return +' )\nreturn Chunk(), Scoped(), Bad, ( "
                     "load( function () return nil end ) )" );
    LUMEN_CHECK_EQ( Values.size(), 4ULL );
    LUMEN_CHECK_TRUE( Tests::IsInteger( Values[0], 5 ) );
    LUMEN_CHECK_TRUE( Tests::IsInteger( Values[1], 9 ) );
    LUMEN_CHECK_TRUE( Values[2].Kind == Parser::EValueKind::Null );
    LUMEN_CHECK_TRUE( Values[3].Kind == Parser::EValueKind::Null );
}

LUMEN_TEST( LuaContext, RequireLoadsAScriptOnceFromTheSearchRoots )
{
    Tests::FLuaFixture Fixture;
    LUMEN_CHECK_HAS_VALUE( Fixture.Files.AddFile( "Mod/helper.lua", "Loads = ( Loads or 0 ) + 1\nreturn { Name = 'helper' }" ) );
    LUMEN_CHECK_HAS_VALUE( Fixture.Files.AddFile( "Mod/sub/deep.lua", "return 'deep'" ) );
    LUMEN_CHECK_HAS_VALUE( Fixture.Files.AddFile( "Std/shared.lua", "return 'shared'" ) );
    Fixture.Make();

    const TVector<Script::FValue> Values =
        Fixture.Run( "local First = require( 'helper' )\nlocal Second = require( 'helper' )\nreturn First == Second, Loads, "
                     "require( 'sub.deep' ), require( 'shared' )" );
    LUMEN_CHECK_EQ( Values.size(), 4ULL );
    LUMEN_CHECK_TRUE( Values[0].bBoolean );
    LUMEN_CHECK_TRUE( Tests::IsInteger( Values[1], 1 ) );
    LUMEN_CHECK_EQ( Values[2].Text, FString( "deep" ) );
    LUMEN_CHECK_EQ( Values[3].Text, FString( "shared" ) );
}

LUMEN_TEST( LuaContext, RequireRefusesWhatLeavesTheRootsOrDoesNotExist )
{
    Tests::FLuaFixture Fixture;
    LUMEN_CHECK_HAS_VALUE( Fixture.Files.AddFile( "secret.lua", "return 'secret'" ) );
    Fixture.Make();

    for ( const FStringView Name : { "../secret", "/secret", "a..b", ".hidden", "with space", "" } )
    {
        const auto Result = Fixture.Context->Execute( FString( "return require( '" ) + FString( Name ) + "' )", "escape.lua" );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_TRUE( Result.Error().Code == Script::EScriptErrorCode::InvalidArguments );
    }

    const auto Missing = Fixture.Context->Execute( "return require( 'nothing' )", "missing.lua" );
    LUMEN_CHECK_HAS_ERROR( Missing );
    LUMEN_CHECK_TRUE( Missing.Error().Code == Script::EScriptErrorCode::UnknownName );
}

LUMEN_TEST( LuaContext, AModuleThatFailsToLoadReportsItsOwnError )
{
    Tests::FLuaFixture Fixture;
    LUMEN_CHECK_HAS_VALUE( Fixture.Files.AddFile( "Mod/bad.lua", "error( 'bad module' )" ) );
    LUMEN_CHECK_HAS_VALUE( Fixture.Files.AddFile( "Mod/worse.lua", "return +" ) );
    Fixture.Make();

    const auto Failing = Fixture.Context->Execute( "return require( 'bad' )", "main.lua" );
    LUMEN_CHECK_HAS_ERROR( Failing );
    LUMEN_CHECK_TRUE( Failing.Error().Message.find( "bad module" ) != FString::npos );

    const auto Broken = Fixture.Context->Execute( "return require( 'worse' )", "main.lua" );
    LUMEN_CHECK_HAS_ERROR( Broken );
    LUMEN_CHECK_TRUE( Broken.Error().Message.find( "worse.lua" ) != FString::npos );
}

LUMEN_TEST( LuaContext, TheLanguageIsNamedAndExtendedAsTheScriptingLayerExpects )
{
    Lua::FLuaLanguage Language;
    LUMEN_CHECK_EQ( Language.GetName(), FStringView( "Lua" ) );
    LUMEN_CHECK_EQ( Language.GetExtensions().size(), 1ULL );
    LUMEN_CHECK_EQ( Language.GetExtensions()[0], FStringView( ".lua" ) );
}

} // namespace Lumen

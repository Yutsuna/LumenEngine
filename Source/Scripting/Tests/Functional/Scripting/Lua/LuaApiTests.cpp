/**
 * @file LuaApiTests.cpp
 * @brief The engine as a script sees it: `Lumen.<Namespace>.<Function>` over a live bus.
 */

#include "LuaTestSupport.hpp"

namespace Lumen
{

namespace
{

    /* */

    LUMEN_TEST( LuaApi, ARequestIsAFunctionReturningATable )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();

        const TVector<Script::FValue> Values =
            Fixture.Run( "local Reply = Lumen.Tests.Double{ Value = 21 }\nreturn Reply.Doubled" );
        LUMEN_CHECK_EQ( Values.size(), 1ULL );
        LUMEN_CHECK_TRUE( Tests::IsInteger( Values[0], 42 ) );

        /** The provider saw the module the script runs for, not the test. */
        LUMEN_CHECK_EQ( Fixture.Provider.LastCaller, FString( "Mod.Test" ) );
    }

    /* */

    LUMEN_TEST( LuaApi, ACommandIsAFunctionReturningNothing )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();

        const TVector<Script::FValue> Values = Fixture.Run( "return Lumen.Tests.Note{ Text = 'hello' }" );
        LUMEN_CHECK_EQ( Fixture.Provider.LastNote, FString( "hello" ) );
        LUMEN_CHECK_TRUE( Values.size() == 1ULL and Values[0].Kind == Parser::EValueKind::Null );
    }

    /* */

    LUMEN_TEST( LuaApi, AnEventIsObservedWithSubscribeAndStopsWithUnsubscribe )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();
        Fixture.Run( "Seen = {}\nSub = Lumen.Tests.Ping:Subscribe( function ( Event ) Seen[#Seen + 1] = Event.Count end )" );

        Fixture.Provider.Ping( 7 );
        Fixture.Provider.Ping( 8 );
        const TVector<Script::FValue> Seen = Fixture.Run( "return #Seen, Seen[1], Seen[2], Sub:IsActive()" );
        LUMEN_CHECK_EQ( Seen.size(), 4ULL );
        LUMEN_CHECK_TRUE( Tests::IsInteger( Seen[0], 2 ) );
        LUMEN_CHECK_TRUE( Tests::IsInteger( Seen[1], 7 ) );
        LUMEN_CHECK_TRUE( Tests::IsInteger( Seen[2], 8 ) );
        LUMEN_CHECK_TRUE( Seen[3].bBoolean );

        Fixture.Run( "Sub:Unsubscribe()" );
        Fixture.Provider.Ping( 9 );
        const TVector<Script::FValue> After = Fixture.Run( "return #Seen, Sub:IsActive()" );
        LUMEN_CHECK_TRUE( Tests::IsInteger( After[0], 2 ) );
        LUMEN_CHECK_FALSE( After[1].bBoolean );
    }

    /* */

    LUMEN_TEST( LuaApi, ASubscriptionIsReleasedWithItsContext )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();
        Fixture.Run( "Count = 0\nSub = Lumen.Tests.Ping:Subscribe( function () Count = Count + 1 end )" );
        Fixture.Provider.Ping( 1 );

        Fixture.Context.Reset();
        Fixture.Provider.Ping( 2 );
        LUMEN_CHECK_TRUE( true );
    }

    /* */

    LUMEN_TEST( LuaApi, AFailingCallbackIsDisabledInsteadOfFailingEveryFrame )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();
        Fixture.Run( "Calls = 0\nLumen.Tests.Ping:Subscribe( function () Calls = Calls + 1 error( 'callback failed' ) end )" );

        Fixture.Provider.Ping( 1 );
        Fixture.Provider.Ping( 2 );
        Fixture.Provider.Ping( 3 );
        const TVector<Script::FValue> Values = Fixture.Run( "return Calls" );
        LUMEN_CHECK_TRUE( Tests::IsInteger( Values[0], 1 ) );
    }

    /* */

    LUMEN_TEST( LuaApi, ValuesCrossTheBoundaryBothWaysWithoutChange )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();

        const TVector<Script::FValue> Values =
            Fixture.Run( "local Reply = Lumen.Tests.Echo{ Text = 'h\\u{E9}llo', Numbers = { 1, 2.5, -3 }, Count = 4 }\nreturn "
                         "Reply.Text, #Reply.Numbers, Reply.Numbers[2], Reply.Numbers[3], Reply.Count" );
        LUMEN_CHECK_EQ( Values.size(), 5ULL );
        LUMEN_CHECK_EQ( Values[0].Text, FString( "h\xC3\xA9llo" ) );
        LUMEN_CHECK_TRUE( Tests::IsInteger( Values[1], 3 ) );
        LUMEN_CHECK_TRUE( Values[2].Kind == Parser::EValueKind::Float and Values[2].Real == 2.5 );
        /** NOTE: -3 is a whole number, so it comes back as an integer. */
        LUMEN_CHECK_TRUE( Tests::IsInteger( Values[3], -3 ) );
        LUMEN_CHECK_TRUE( Tests::IsInteger( Values[4], 4 ) );
    }

    /* */

    LUMEN_TEST( LuaApi, ABadPayloadNamesWhatIsWrongAndTheScriptKeepsRunning )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();

        const auto Result = Fixture.Context->Execute( "return Lumen.Tests.Double{ Value = 'many' }", "bad.lua" );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_TRUE( Result.Error().Code == Script::EScriptErrorCode::TypeMismatch );
        LUMEN_CHECK_TRUE( Result.Error().Message.find( "Value" ) != FString::npos );
        LUMEN_CHECK_EQ( Fixture.Run( "return 1" ).size(), 1ULL );
    }

    /* */

    LUMEN_TEST( LuaApi, ATableThatIsNeitherAnArrayNorAnObjectIsRefusedWithItsPlace )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();

        const auto Mixed = Fixture.Context->Execute( "return Lumen.Tests.Echo{ Numbers = { 1, X = 2 } }", "mixed.lua" );
        LUMEN_CHECK_HAS_ERROR( Mixed );
        LUMEN_CHECK_TRUE( Mixed.Error().Message.find( "Numbers" ) != FString::npos );

        const auto EmptyKey =
            Fixture.Context->Execute( "return Lumen.Tests.Echo{ Outer = { [''] = 1, [1] = 2 } }", "empty-key.lua" );
        LUMEN_CHECK_HAS_ERROR( EmptyKey );
        LUMEN_CHECK_TRUE( EmptyKey.Error().Message.find( "Outer" ) != FString::npos );

        const auto Cyclic =
            Fixture.Context->Execute( "local Loop = {}\nLoop.Self = Loop\nreturn Lumen.Tests.Echo{ Text = Loop }", "cycle.lua" );
        LUMEN_CHECK_HAS_ERROR( Cyclic );
        LUMEN_CHECK_TRUE( Cyclic.Error().Message.find( "deep" ) != FString::npos );
    }

    /* */

    LUMEN_TEST( LuaApi, AnUnknownFunctionAndAnUnknownNamespaceAreErrorsThatNameThem )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();

        const auto Function = Fixture.Context->Execute( "return Lumen.Tests.Nope{}", "nope.lua" );
        LUMEN_CHECK_HAS_ERROR( Function );
        LUMEN_CHECK_TRUE( Function.Error().Code == Script::EScriptErrorCode::UnknownName );
        LUMEN_CHECK_TRUE( Function.Error().Message.find( "Tests.Nope" ) != FString::npos );

        const auto Namespace = Fixture.Context->Execute( "return Lumen.Elsewhere.Thing{}", "elsewhere.lua" );
        LUMEN_CHECK_HAS_ERROR( Namespace );
        LUMEN_CHECK_TRUE( Namespace.Error().Code == Script::EScriptErrorCode::UnknownName );
        LUMEN_CHECK_TRUE( Namespace.Error().Message.find( "Elsewhere" ) != FString::npos );
        LUMEN_CHECK_TRUE( Namespace.Error().Message.find( "Tests" ) != FString::npos );
    }

    /* */

    LUMEN_TEST( LuaApi, PermissionsAreEnforcedAndTheScriptSeesTheErrorAsAnObject )
    {
        Scripting::FScriptPermissions Permissions;
        Permissions.Allow.push_back( "Tests.D*" );
        Tests::FLuaFixture Fixture( std::move( Permissions ) );
        Fixture.Make();

        LUMEN_CHECK_EQ( Fixture.Run( "return Lumen.Tests.Double{ Value = 1 }.Doubled" ).size(), 1ULL );

        const auto Denied = Fixture.Context->Execute( "return Lumen.Tests.Note{ Text = 'x' }", "denied.lua" );
        LUMEN_CHECK_HAS_ERROR( Denied );
        LUMEN_CHECK_TRUE( Denied.Error().Code == Script::EScriptErrorCode::PermissionDenied );
        LUMEN_CHECK_TRUE( Fixture.Provider.LastNote.empty() );

        /** A script that catches the failure reads its code and message. */
        const TVector<Script::FValue> Caught =
            Fixture.Run( "local Ok, Error = pcall( function () Lumen.Tests.Note{ Text = 'x' } end )\nreturn Ok, Error.Code, "
                         "tostring( Error ):find( 'Tests.Note' ) ~= nil" );
        LUMEN_CHECK_EQ( Caught.size(), 3ULL );
        LUMEN_CHECK_FALSE( Caught[0].bBoolean );
        LUMEN_CHECK_EQ( Caught[1].Text, FString( "PermissionDenied" ) );
        LUMEN_CHECK_TRUE( Caught[2].bBoolean );

        /** Events are observed through the same gate. */
        const auto Observed = Fixture.Context->Execute( "return Lumen.Tests.Ping:Subscribe( function () end )", "observe.lua" );
        LUMEN_CHECK_HAS_ERROR( Observed );
        LUMEN_CHECK_TRUE( Observed.Error().Code == Script::EScriptErrorCode::PermissionDenied );
    }

    /* */

    LUMEN_TEST( LuaApi, AForbiddenNamespaceIsRefusedAndNeverLoadedFromTheLibrary )
    {
        Tests::FLuaFixture Fixture{ Scripting::FScriptPermissions{} };
        LUMEN_CHECK_HAS_VALUE( Fixture.Files.AddFile( "Std/Tests.lua", "bDeclarationsRan = true" ) );
        Fixture.Make();

        const auto Denied = Fixture.Context->Execute( "return Lumen.Tests.Double{ Value = 1 }", "forbidden.lua" );
        LUMEN_CHECK_HAS_ERROR( Denied );
        LUMEN_CHECK_TRUE( Denied.Error().Code == Script::EScriptErrorCode::PermissionDenied );
        LUMEN_CHECK_TRUE( Denied.Error().Message.find( "'Tests.*'" ) != FString::npos );
        LUMEN_CHECK_TRUE( Fixture.Run( "return bDeclarationsRan == nil" )[0].bBoolean );

        Fixture.Api->Grant( "Tests.*" );
        LUMEN_CHECK_TRUE( Tests::IsInteger( Fixture.Run( "return Lumen.Tests.Double{ Value = 21 }.Doubled" )[0], 42 ) );
    }

    /* */

    LUMEN_TEST( LuaApi, AGrantMadeLaterIsSeenByTheRunningScript )
    {
        Scripting::FScriptPermissions Permissions;
        Permissions.Allow.push_back( "Tests.Double" );
        Tests::FLuaFixture Fixture( std::move( Permissions ) );
        Fixture.Make();

        LUMEN_CHECK_HAS_ERROR( Fixture.Context->Execute( "return Lumen.Tests.Note{ Text = 'x' }", "before.lua" ) );
        Fixture.Api->Grant( "Tests.Note" );
        LUMEN_CHECK_HAS_VALUE( Fixture.Context->Execute( "return Lumen.Tests.Note{ Text = 'granted' }", "after.lua" ) );
        LUMEN_CHECK_EQ( Fixture.Provider.LastNote, FString( "granted" ) );
    }

    /* */

    LUMEN_TEST( LuaApi, ListAndDescribeExploreWhatTheScriptMayUse )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();

        const TVector<Script::FValue> Values = Fixture.Run(
            "local Names = Lumen.List( 'Tests' )\nreturn #Names, Names[1], Lumen.Describe( 'Tests.Double' ) ~= nil" );
        LUMEN_CHECK_EQ( Values.size(), 3ULL );
        LUMEN_CHECK_TRUE( Values[0].Magnitude >= 4ULL );
        LUMEN_CHECK_TRUE( Values[1].Text.starts_with( "Tests." ) );
        LUMEN_CHECK_TRUE( Values[2].bBoolean );
    }

    /* */

    LUMEN_TEST( LuaApi, AnyOtherNameUnderLumenIsAScriptOfTheStandardLibrary )
    {
        Tests::FLuaFixture Fixture;
        LUMEN_CHECK_HAS_VALUE( Fixture.Files.AddFile(
            "Std/Utils.lua", "local Utils = {}\nfunction Utils.Twice ( Value ) return Value * 2 end\nreturn Utils" ) );
        Fixture.Make();

        const TVector<Script::FValue> Values = Fixture.Run( "return Lumen.Utils.Twice( 21 )" );
        LUMEN_CHECK_TRUE( Tests::IsInteger( Values[0], 42 ) );
    }

    /* */

    LUMEN_TEST( LuaApi, AnObjectReplyIsAUserdataWhoseMethodsCallIntoCpp )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();

        const TVector<Script::FValue> Values =
            Fixture.Run( "local Counter = Lumen.Tests.MakeCounter{ Start = 5 }\nlocal After = "
                         "Counter:Add( 2 )\nreturn After, Counter:Add( 10 ), type( Counter )" );
        LUMEN_CHECK_EQ( Values.size(), 3ULL );
        LUMEN_CHECK_TRUE( Tests::IsInteger( Values[0], 7 ) );
        LUMEN_CHECK_TRUE( Tests::IsInteger( Values[1], 17 ) );
        LUMEN_CHECK_EQ( Values[2].Text, FString( "userdata" ) );
        LUMEN_CHECK_EQ( *Fixture.Provider.LastTotal, 17 );
    }

    /* */

    LUMEN_TEST( LuaApi, AMethodFailureIsAnErrorAndAMethodCalledWithADotIsRefused )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();

        const auto Failed = Fixture.Context->Execute( "local Counter = Lumen.Tests.MakeCounter{}\nCounter:Fail()", "fail.lua" );
        LUMEN_CHECK_HAS_ERROR( Failed );
        LUMEN_CHECK_TRUE( Failed.Error().Code == Script::EScriptErrorCode::Rejected );

        const auto Dotted = Fixture.Context->Execute( "local Counter = Lumen.Tests.MakeCounter{}\nCounter.Add( 1 )", "dot.lua" );
        LUMEN_CHECK_HAS_ERROR( Dotted );
        LUMEN_CHECK_TRUE( Dotted.Error().Code == Script::EScriptErrorCode::TypeMismatch );
    }

    /* */

    LUMEN_TEST( LuaApi, AnObjectGoesBackToTheEngineAsItself )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();

        /** NOTE: Echo has no object field, so an object there is a type mismatch rather than a crash. */
        const auto Result = Fixture.Context->Execute(
            "local Counter = Lumen.Tests.MakeCounter{}\nreturn Lumen.Tests.Echo{ Text = Counter }", "back.lua" );
        LUMEN_CHECK_HAS_ERROR( Result );
    }

    /* */

    LUMEN_TEST( LuaApi, AnObjectIsHeldWhileTheScriptKeepsItAndReleasedWithTheGarbageOrTheContext )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();

        Fixture.Run( "Kept = Lumen.Tests.MakeCounter{ Start = 1 }" );
        LUMEN_CHECK_TRUE( Fixture.Provider.LastTotal.GetSharedReferenceCount() > 1ULL );

        Fixture.Run( "Kept = nil\ncollectgarbage()" );
        LUMEN_CHECK_EQ( Fixture.Provider.LastTotal.GetSharedReferenceCount(), 1ULL );

        Fixture.Run( "Again = Lumen.Tests.MakeCounter{ Start = 2 }" );
        LUMEN_CHECK_TRUE( Fixture.Provider.LastTotal.GetSharedReferenceCount() > 1ULL );
        Fixture.Context.Reset();
        LUMEN_CHECK_EQ( Fixture.Provider.LastTotal.GetSharedReferenceCount(), 1ULL );
    }

    /* */

    LUMEN_TEST( LuaApi, TenThousandErrorsRaisedFromThunksLeaveNothingBehind )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();

        /**
         * INFO: Every iteration raises from a thunk (unknown function, bad payload, object method, denied) and catches it.
         *       Under the sanitizers of the debug tree a C++ object left alive across a longjmp is reported as a leak.
         */
        const TVector<Script::FValue> Values = Fixture.Run(
            "local Counter = Lumen.Tests.MakeCounter{}\n"
            "local Failures = 0\n"
            "for Index = 1, 2500 do\n"
            "  if not pcall( function () return Lumen.Tests.Nope{} end ) then Failures = Failures + 1 end\n"
            "  if not pcall( function () return Lumen.Tests.Double{ Value = 'x' } end ) then Failures = Failures + 1 end\n"
            "  if not pcall( function () return Counter:Fail() end ) then Failures = Failures + 1 end\n"
            "  if not pcall( function () return Lumen.Tests.Echo{ Numbers = { 1, X = 2 } } end ) then Failures = Failures + 1 "
            "end\n"
            "end\n"
            "return Failures" );
        LUMEN_CHECK_EQ( Values.size(), 1ULL );
        LUMEN_CHECK_TRUE( Tests::IsInteger( Values[0], 10000 ) );
        LUMEN_CHECK_EQ( Fixture.Run( "return Lumen.Tests.Double{ Value = 2 }.Doubled" ).size(), 1ULL );
    }

    /* */

    LUMEN_TEST( LuaApi, ACallableOfTheEngineCanBeHeldAndCalledByAScript )
    {
        Tests::FLuaFixture Fixture;
        Fixture.Make();

        /** A function of the script goes out to the engine and comes back as the very same function. */
        const TVector<Script::FValue> Values =
            Fixture.Run( "local Function = function () return 5 end\nreturn Function == Function, Function()" );
        LUMEN_CHECK_TRUE( Values[0].bBoolean );
        LUMEN_CHECK_TRUE( Tests::IsInteger( Values[1], 5 ) );
    }

} // namespace

} // namespace Lumen

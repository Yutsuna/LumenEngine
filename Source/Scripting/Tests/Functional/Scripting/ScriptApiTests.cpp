/**
 * @file ScriptApiTests.cpp
 * @brief The script API over a live bus: what is listed, called and observed, and what permissions refuse.
 */

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>

#include <Scripting/ScriptApi.hpp>

#include <Tests/UnitTest.hpp>

#include "FakeLanguage.hpp"
#include "TestProvider.hpp"

namespace Lumen
{

namespace
{

    /** @brief What a script function registered for an event is. */
    class FRecordingCallable final : public Script::ICallable
    {
    public:

        [[nodiscard]] Script::TScriptResult<Script::FValue>
        Call ( const TSpan<const Script::FValue> InArguments ) noexcept override
        {
            ++Calls;
            if ( not InArguments.empty() )
            {
                Last = InArguments[0];
            }
            return Script::FValue::MakeNull();
        }

        UInt32 Calls = 0U;
        Script::FValue Last;
    };

    [[nodiscard]] Script::FValue ObjectOf ( const FStringView InKey, const Int64 InValue )
    {
        Script::FValue Object = Script::FValue::MakeObject();
        Object.Append( FString( InKey ), Script::FValue::MakeInteger( static_cast<UInt64>( InValue ), false ) );
        return Object;
    }

    [[nodiscard]] Bool Has ( const TVector<Scripting::FScriptApiEntry> &InEntries, const FStringView InName ) noexcept
    {
        for ( const Scripting::FScriptApiEntry &Entry : InEntries )
        {
            if ( Entry.QualifiedName == InName )
            {
                return true;
            }
        }
        return false;
    }

    struct FApiFixture
    {
        FApiFixture ()
        {
            LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );
        }

        ~FApiFixture ()
        {
            Provider.OnStop();
        }

        [[nodiscard]] Scripting::FScriptApi Make ( const FStringView InCaller, Scripting::FScriptPermissions InPermissions )
        {
            return Scripting::FScriptApi( Bus, InCaller, std::move( InPermissions ) );
        }

        Runtime::FEngineBus Bus;
        Tests::FProviderModule Provider{ Bus };
    };

} // namespace

LUMEN_TEST( ScriptApi, EveryScriptableTopicIsListedUnderItsNamespaceWithNoListingToWrite )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FApiFixture Fixture;
    const Scripting::FScriptApi Api = Fixture.Make( "Mod", Scripting::FScriptPermissions::AllowEverything() );

    const TVector<Scripting::FScriptApiEntry> Entries = Api.List();
    LUMEN_CHECK_TRUE( Has( Entries, "Tests.Double" ) );
    LUMEN_CHECK_TRUE( Has( Entries, "Tests.Note" ) );
    LUMEN_CHECK_TRUE( Has( Entries, "Tests.Ping" ) );

    const TVector<Scripting::FScriptApiEntry> Tests = Api.List( "Tests" );
    LUMEN_CHECK_EQ( Tests.size(), 3ULL );
    for ( const Scripting::FScriptApiEntry &Entry : Tests )
    {
        LUMEN_CHECK_EQ( Entry.Namespace, FString( "Tests" ) );
        LUMEN_CHECK_EQ( Entry.QualifiedName, Entry.Namespace + "." + Entry.Member );
    }
    LUMEN_CHECK_EQ( Tests[0].Member, FString( "Double" ) );

    const TVector<FString> Namespaces = Api.ListNamespaces();
    LUMEN_CHECK_EQ( Namespaces.size(), 1ULL );
    LUMEN_CHECK_EQ( Namespaces[0], FString( "Tests" ) );
}

LUMEN_TEST( ScriptApi, ATopicRegisteredLaterAppearsWithoutAnyScriptingCode )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FApiFixture Fixture;
    const Scripting::FScriptApi Api = Fixture.Make( "Mod", Scripting::FScriptPermissions::AllowEverything() );
    LUMEN_CHECK_FALSE( Has( Api.List(), "Other.Double" ) );

    Fixture.Provider.ServeOther();
    LUMEN_CHECK_TRUE( Has( Api.List(), "Other.Double" ) );
    LUMEN_CHECK_EQ( Api.ListNamespaces().size(), 2ULL );

    Script::FCallArena Arena;
    const auto Reply = Api.Call( "Other.Double", ObjectOf( "Value", 4 ), Arena );
    LUMEN_CHECK_HAS_VALUE( Reply );
}

LUMEN_TEST( ScriptApi, ARequestIsAFunctionReturningItsReplyAndSeesTheCaller )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FApiFixture Fixture;
    const Scripting::FScriptApi Api = Fixture.Make( "Mod.Rainbow", Scripting::FScriptPermissions::AllowEverything() );

    Script::FCallArena Arena;
    const auto Reply = Api.Call( "Tests.Double", ObjectOf( "Value", 21 ), Arena );
    LUMEN_CHECK_HAS_VALUE( Reply );
    LUMEN_CHECK_TRUE( Reply->Kind == Parser::EValueKind::Object );
    LUMEN_CHECK_EQ( Fixture.Provider.LastCaller, FString( "Mod.Rainbow" ) );

    const auto Doubled = Script::FromValue<Tests::FDoubleReply>( *Reply, Arena );
    LUMEN_CHECK_HAS_VALUE( Doubled );
    LUMEN_CHECK_EQ( Doubled->Doubled, 42 );
}

LUMEN_TEST( ScriptApi, ACommandIsAFunctionReturningNothing )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FApiFixture Fixture;
    const Scripting::FScriptApi Api = Fixture.Make( "Mod", Scripting::FScriptPermissions::AllowEverything() );

    Script::FValue Note = Script::FValue::MakeObject();
    Note.Append( "Text", Script::FValue::MakeString( "hello" ) );
    Script::FCallArena Arena;
    const auto Reply = Api.Call( "Tests.Note", Note, Arena );
    LUMEN_CHECK_HAS_VALUE( Reply );
    LUMEN_CHECK_TRUE( Reply->Kind == Parser::EValueKind::Null );
    LUMEN_CHECK_EQ( Fixture.Provider.LastNote, FString( "hello" ) );
}

LUMEN_TEST( ScriptApi, AnEventIsObservedAndNotCalled )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FApiFixture Fixture;
    const Scripting::FScriptApi Api = Fixture.Make( "Mod", Scripting::FScriptPermissions::AllowEverything() );

    Script::FCallArena Arena;
    const auto Called = Api.Call( "Tests.Ping", Script::FValue::MakeNull(), Arena );
    LUMEN_CHECK_HAS_ERROR( Called );
    LUMEN_CHECK_TRUE( Called.Error().Code == Script::EScriptErrorCode::InvalidArguments );

    TSharedPtr<FRecordingCallable> Callable = MakeShared<FRecordingCallable>();
    auto Subscription                       = Api.Subscribe( "Tests.Ping", StaticCastSharedPtr<Script::ICallable>( Callable ) );
    LUMEN_CHECK_HAS_VALUE( Subscription );

    Fixture.Provider.Ping( 7 );
    LUMEN_CHECK_EQ( Callable->Calls, 1U );
    LUMEN_CHECK_TRUE( Callable->Last.Kind == Parser::EValueKind::Object );

    *Subscription = {};
    Fixture.Provider.Ping( 8 );
    LUMEN_CHECK_EQ( Callable->Calls, 1U );

    /** NOTE: A request is called, so observing it is refused. */
    const auto Observed = Api.Subscribe( "Tests.Double", StaticCastSharedPtr<Script::ICallable>( Callable ) );
    LUMEN_CHECK_HAS_ERROR( Observed );
    LUMEN_CHECK_TRUE( Observed.Error().Code == Script::EScriptErrorCode::InvalidArguments );
}

LUMEN_TEST( ScriptApi, PermissionsFilterTheListingAndRefuseEveryWayInToAForbiddenFunction )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FApiFixture Fixture;
    Fixture.Provider.ServeOther();

    Scripting::FScriptPermissions Permissions;
    Permissions.Allow.push_back( "Tests.D*" );
    const Scripting::FScriptApi Api = Fixture.Make( "Mod", std::move( Permissions ) );

    const TVector<Scripting::FScriptApiEntry> Entries = Api.List();
    LUMEN_CHECK_EQ( Entries.size(), 1ULL );
    LUMEN_CHECK_EQ( Entries[0].QualifiedName, FString( "Tests.Double" ) );
    LUMEN_CHECK_EQ( Api.ListNamespaces().size(), 1ULL );
    LUMEN_CHECK_TRUE( Api.HasNamespace( "Tests" ) and Api.HasNamespace( "Other" ) );
    LUMEN_CHECK_FALSE( Api.HasNamespace( "Elsewhere" ) or Api.HasNamespace( "Oth" ) or Api.HasNamespace( "" ) );

    Script::FCallArena Arena;
    LUMEN_CHECK_HAS_VALUE( Api.Call( "Tests.Double", ObjectOf( "Value", 1 ), Arena ) );

    const auto Called = Api.Call( "Other.Double", ObjectOf( "Value", 1 ), Arena );
    LUMEN_CHECK_HAS_ERROR( Called );
    LUMEN_CHECK_TRUE( Called.Error().Code == Script::EScriptErrorCode::PermissionDenied );
    LUMEN_CHECK_TRUE( Called.Error().Message.find( "Other.Double" ) != FString::npos );

    TSharedPtr<FRecordingCallable> Callable = MakeShared<FRecordingCallable>();
    const auto Observed                     = Api.Subscribe( "Tests.Ping", StaticCastSharedPtr<Script::ICallable>( Callable ) );
    LUMEN_CHECK_HAS_ERROR( Observed );
    LUMEN_CHECK_TRUE( Observed.Error().Code == Script::EScriptErrorCode::PermissionDenied );

    const auto Described = Api.Describe( "Tests.Note" );
    LUMEN_CHECK_HAS_ERROR( Described );
    LUMEN_CHECK_TRUE( Described.Error().Code == Script::EScriptErrorCode::PermissionDenied );

    /** NOTE: A denied topic that does not exist is denied as well: a refusal reveals nothing. */
    const auto Missing = Api.Find( "Nothing.Here" );
    LUMEN_CHECK_HAS_ERROR( Missing );
    LUMEN_CHECK_TRUE( Missing.Error().Code == Script::EScriptErrorCode::PermissionDenied );
}

LUMEN_TEST( ScriptApi, AGrantOpensTheFunctionForTheRestOfTheSession )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FApiFixture Fixture;
    Scripting::FScriptApi Api = Fixture.Make( "Mod", {} );
    LUMEN_CHECK_TRUE( Api.List().empty() );

    Api.Grant( "Tests.*" );
    LUMEN_CHECK_EQ( Api.List().size(), 3ULL );
    Script::FCallArena Arena;
    LUMEN_CHECK_HAS_VALUE( Api.Call( "Tests.Double", ObjectOf( "Value", 1 ), Arena ) );
}

LUMEN_TEST( ScriptApi, AnUnknownNameIsReportedAndAFunctionDescribesItsPayload )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FApiFixture Fixture;
    const Scripting::FScriptApi Api = Fixture.Make( "Mod", Scripting::FScriptPermissions::AllowEverything() );

    const auto Missing = Api.Find( "Tests.Missing" );
    LUMEN_CHECK_HAS_ERROR( Missing );
    LUMEN_CHECK_TRUE( Missing.Error().Code == Script::EScriptErrorCode::UnknownName );

    const auto Schema = Api.Describe( "Tests.Double" );
    LUMEN_CHECK_HAS_VALUE( Schema );
    LUMEN_CHECK_TRUE( Schema->Kind == Parser::EValueKind::Object );
}

LUMEN_TEST( ScriptApi, ATopicWithdrawnAfterTheListingAnswersUnknown )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FApiFixture Fixture;
    const Scripting::FScriptApi Api = Fixture.Make( "Mod", Scripting::FScriptPermissions::AllowEverything() );
    LUMEN_CHECK_HAS_VALUE( Api.Find( "Tests.Double" ) );

    Fixture.Provider.OnStop();
    const auto Gone = Api.Find( "Tests.Double" );
    LUMEN_CHECK_HAS_ERROR( Gone );
    LUMEN_CHECK_TRUE( Gone.Error().Code == Script::EScriptErrorCode::UnknownName );
}

LUMEN_TEST( ScriptApi, AContextOfAnyLanguageDrivesTheApiThroughItsInstalledView )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FApiFixture Fixture;
    Tests::FFakeLanguage Language( "Fake", ".fake" );

    Scripting::FScriptContextDesc Desc;
    Desc.Name    = "Mod";
    auto Context = Language.CreateContext( Desc );
    LUMEN_CHECK_HAS_VALUE( Context );
    LUMEN_CHECK_EQ( Language.CreatedContexts, 1U );

    LUMEN_CHECK_HAS_ERROR( ( *Context )->Execute( "Tests.Double {\"Value\":1}", "before" ) );

    LUMEN_CHECK_HAS_VALUE( ( *Context )
                               ->InstallApi( MakeShared<Scripting::FScriptApi>(
                                   Fixture.Bus, "Mod", Scripting::FScriptPermissions::AllowEverything() ) ) );
    const auto Results = ( *Context )->Execute( "Tests.Double {\"Value\":5}", "chunk" );
    LUMEN_CHECK_HAS_VALUE( Results );
    LUMEN_CHECK_EQ( Results->size(), 1ULL );

    LUMEN_CHECK_TRUE( ( *Context )->HasHook( "OnLoad" ) );
    LUMEN_CHECK_FALSE( ( *Context )->HasHook( "OnUnload" ) );
    LUMEN_CHECK_HAS_ERROR( ( *Context )->CallHook( "OnUnload", {} ) );
    LUMEN_CHECK_HAS_VALUE( ( *Context )->CallHook( "OnLoad", {} ) );
}

} // namespace Lumen

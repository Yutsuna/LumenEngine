/**
 * @file ScriptingModuleTests.cpp
 * @brief The scripting provider on a headless bus: languages registered by plugins, found by clients, shown by the console.
 */

#include <ScriptingModule.hpp>

#include <Algo/Any.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>

#include <Parser/ParserPath.hpp>

#include <Scripting/ReplService.hpp>
#include <Scripting/ScriptApi.hpp>
#include <Scripting/ScriptLanguageRegistrar.hpp>
#include <Scripting/ScriptPermissions.hpp>
#include <Scripting/ScriptingService.hpp>

#include <Tests/UnitTest.hpp>

#include "FakeLanguage.hpp"
#include "ScriptingTestModules.hpp"
#include "TestProvider.hpp"

namespace Lumen
{

namespace
{

    using Tests::FLanguageHost;

    /** @brief A module looking for a language, the way the mod manager does. */
    class FClientModule final : public Runtime::FEngineModule
    {
    public:

        explicit FClientModule ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Client" )
        {
            /* */
        }

        [[nodiscard]] Runtime::TRuntimeResult<Scripting::FScriptLanguageRef>
        Lookup ( const FStringView InName, const FStringView InExtension = {} ) noexcept
        {
            return CallService(
                Topics::Scripting::FindLanguage,
                Scripting::FScriptLanguageQuery{ .Name = FString( InName ), .Extension = FString( InExtension ) } );
        }

        [[nodiscard]] Scripting::IScriptLanguage *Find ( const FStringView InName, const FStringView InExtension = {} ) noexcept
        {
            const auto Found = Lookup( InName, InExtension );
            return Found ? Found->Language : nullptr;
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            return {};
        }
    };

    [[nodiscard]] Runtime::FEngineConfig MakeConfig ( const Bool bEnabled )
    {
        Runtime::FEngineConfig Config;
        Config.PluginConfigs = Parser::FParserValue::MakeObject();
        LUMEN_CHECK_HAS_VALUE(
            Parser::AssignPath( Config.PluginConfigs, "Scripting.bEnabled", Parser::FParserValue::MakeBool( bEnabled ) ) );
        return Config;
    }

    [[nodiscard]] Bool Contains ( const FString &InText, const FStringView InPart ) noexcept
    {
        return InText.find( InPart ) != FString::npos;
    }

    /** @brief The provider with a console and a client, started in the order the engine starts them. */
    struct FScriptingFixture
    {
        explicit FScriptingFixture ( const Bool bEnabled = true ) : Config( MakeConfig( bEnabled ) )
        {
            Scripting = MakeUnique<Scripting::FScriptingModule>( Bus, Config );
            LUMEN_CHECK_HAS_VALUE( Scripting->OnStart() );
            LUMEN_CHECK_HAS_VALUE( Client.OnStart() );
        }

        ~FScriptingFixture ()
        {
            Client.OnStop();
            Scripting->OnStop();
        }

        Runtime::FEngineBus Bus;
        Runtime::FEngineConfig Config;
        TUniquePtr<Scripting::FScriptingModule> Scripting;
        FClientModule Client{ Bus };
    };

} // namespace

LUMEN_TEST( ScriptingModule, ALanguageRegisteredByAPluginIsFoundByNameAndExtension )
{
    FScriptingFixture Fixture;
    Tests::FFakeLanguage Language( "Fake", ".fake" );
    FLanguageHost Host( Fixture.Bus, "ScriptingFake", Language );
    LUMEN_CHECK_HAS_VALUE( Host.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Host.Registration );

    LUMEN_CHECK_TRUE( Fixture.Client.Find( "fake" ) == &Language );
    LUMEN_CHECK_TRUE( Fixture.Client.Find( "", ".FAKE" ) == &Language );
    LUMEN_CHECK_TRUE( Fixture.Client.Find( "Other" ) == nullptr );
    LUMEN_CHECK_TRUE( Fixture.Client.Find( "", ".other" ) == nullptr );

    Host.OnStop();
}

LUMEN_TEST( ScriptingModule, AQueryNeedsANameOrAnExtension )
{
    FScriptingFixture Fixture;
    const auto Reply = Fixture.Client.Lookup( "", "" );
    LUMEN_CHECK_HAS_ERROR( Reply );
    LUMEN_CHECK_TRUE( Contains( Reply.Error().Message, "name or its file extension" ) );
}

LUMEN_TEST( ScriptingModule, StoppingThePluginReleasesItsLanguage )
{
    FScriptingFixture Fixture;
    Tests::FFakeLanguage Language( "Fake", ".fake" );
    FLanguageHost Host( Fixture.Bus, "ScriptingFake", Language );
    LUMEN_CHECK_HAS_VALUE( Host.OnStart() );
    LUMEN_CHECK_TRUE( Fixture.Client.Find( "Fake" ) == &Language );

    Host.OnStop();
    LUMEN_CHECK_TRUE( Fixture.Client.Find( "Fake" ) == nullptr );
    LUMEN_CHECK_TRUE( Fixture.Client.Find( "", ".fake" ) == nullptr );

    /** NOTE: The name is free for a successor. */
    Tests::FFakeLanguage Successor( "Fake", ".fake" );
    FLanguageHost Next( Fixture.Bus, "ScriptingFakeToo", Successor );
    LUMEN_CHECK_HAS_VALUE( Next.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Next.Registration );
    LUMEN_CHECK_TRUE( Fixture.Client.Find( "Fake" ) == &Successor );
    Next.OnStop();
}

LUMEN_TEST( ScriptingModule, ALanguageNameAnotherPluginHoldsIsRefusedNamingIt )
{
    FScriptingFixture Fixture;
    Tests::FFakeLanguage First( "Fake", ".fake" );
    Tests::FFakeLanguage Rival( "FAKE", ".other" );
    FLanguageHost Holder( Fixture.Bus, "ScriptingFake", First );
    FLanguageHost Claimant( Fixture.Bus, "ScriptingRival", Rival );
    LUMEN_CHECK_HAS_VALUE( Holder.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Claimant.OnStart() );

    LUMEN_CHECK_HAS_VALUE( Holder.Registration );
    LUMEN_CHECK_HAS_ERROR( Claimant.Registration );
    LUMEN_CHECK_TRUE( Contains( Claimant.Registration.Error().Message, "ScriptingFake" ) );
    LUMEN_CHECK_TRUE( Fixture.Client.Find( "Fake" ) == &First );

    Claimant.OnStop();
    Holder.OnStop();
}

LUMEN_TEST( ScriptingModule, ADisabledProviderAnswersNothingSoARegistrationIsRefused )
{
    FScriptingFixture Fixture( false );
    Tests::FFakeLanguage Language( "Fake", ".fake" );
    FLanguageHost Host( Fixture.Bus, "ScriptingFake", Language );
    LUMEN_CHECK_HAS_VALUE( Host.OnStart() );

    LUMEN_CHECK_HAS_ERROR( Host.Registration );
    LUMEN_CHECK_TRUE( Fixture.Client.Find( "Fake" ) == nullptr );
    LUMEN_CHECK_HAS_ERROR( Fixture.Bus.Request( Topics::Scripting::ListLanguages, Scripting::FScriptEmptyQuery{} ) );
    Host.OnStop();
}

LUMEN_TEST( ScriptingModule, TheServiceListsTheRegisteredLanguages )
{
    FScriptingFixture Fixture;

    const auto Builtin = Fixture.Bus.Request( Topics::Scripting::ListLanguages, Scripting::FScriptEmptyQuery{} );
    LUMEN_CHECK_HAS_VALUE( Builtin );
    LUMEN_CHECK_EQ( Builtin->Languages.size(), 1ULL );
    LUMEN_CHECK_EQ( Builtin->Languages[0].Name, FString( "Lua" ) );
    LUMEN_CHECK_EQ( Builtin->Languages[0].Extensions[0], FString( ".lua" ) );

    Tests::FFakeLanguage Language( "Fake", ".fake" );
    FLanguageHost Host( Fixture.Bus, "ScriptingFake", Language );
    LUMEN_CHECK_HAS_VALUE( Host.OnStart() );

    const auto Listed = Fixture.Bus.Request( Topics::Scripting::ListLanguages, Scripting::FScriptEmptyQuery{} );
    LUMEN_CHECK_HAS_VALUE( Listed );
    LUMEN_CHECK_EQ( Listed->Languages.size(), 2ULL );
    LUMEN_CHECK_EQ( Listed->Languages[1].Name, FString( "Fake" ) );
    LUMEN_CHECK_EQ( Listed->Languages[1].Extensions[0], FString( ".fake" ) );
    Host.OnStop();
}

LUMEN_TEST( ScriptingModule, TheScriptApiExploresNamespacesDownToASchema )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FScriptingFixture Fixture;
    Tests::FProviderModule Provider( Fixture.Bus );
    LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );
    const Scripting::FScriptApi Api( Fixture.Bus, "Console", Scripting::FScriptPermissions::AllowEverything() );

    LUMEN_CHECK_TRUE( Algo::AnyOf( Api.ListNamespaces(), [] ( const FString &InName )
    {
        return InName == "Tests";
    } ) );
    LUMEN_CHECK_EQ( Api.List( "Tests" ).size(), 3ULL );

    const auto Detail = Api.Describe( "Tests.Double" );
    LUMEN_CHECK_HAS_VALUE( Detail );
    LUMEN_CHECK_TRUE( Detail->Kind == Parser::EValueKind::Object );

    const auto Unknown = Api.Describe( "Nothing.Here" );
    LUMEN_CHECK_HAS_ERROR( Unknown );
    LUMEN_CHECK_TRUE( Unknown.Error().Code == Script::EScriptErrorCode::UnknownName );

    Provider.OnStop();
}

LUMEN_TEST( ScriptingModule, StoppingTheProviderRemovesItsServices )
{
    FScriptingFixture Fixture;
    LUMEN_CHECK_HAS_VALUE( Fixture.Bus.Request( Topics::Scripting::ListLanguages, Scripting::FScriptEmptyQuery{} ) );
    Fixture.Scripting->OnStop();
    LUMEN_CHECK_HAS_ERROR( Fixture.Bus.Request( Topics::Scripting::ListLanguages, Scripting::FScriptEmptyQuery{} ) );
}

LUMEN_TEST( ScriptingModule, ProvidesTheLuaLanguageWhichCreatesWorkingContexts )
{
    FScriptingFixture Fixture;

    Scripting::IScriptLanguage *const Lua = Fixture.Client.Find( "Lua" );
    LUMEN_CHECK_TRUE( Lua != nullptr );
    LUMEN_CHECK_TRUE( Fixture.Client.Find( "", ".lua" ) == Lua );

    Scripting::FScriptContextDesc Desc;
    Desc.Name    = "FromTheProvider";
    auto Created = Lua->CreateContext( Desc );
    LUMEN_CHECK_HAS_VALUE( Created );
    auto Results = ( *Created )->Execute( "return 6 * 7", "provider.lua" );
    LUMEN_CHECK_HAS_VALUE( Results );
    LUMEN_CHECK_EQ( Results->size(), USize( 1U ) );
}

} // namespace Lumen

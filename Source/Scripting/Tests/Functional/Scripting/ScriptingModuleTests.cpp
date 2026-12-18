/**
 * @file ScriptingModuleTests.cpp
 * @brief The scripting provider on a headless bus: languages registered by plugins, found by clients, shown by the console.
 */

#include <ScriptingModule.hpp>

#include <Console/ConsoleRegistrar.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineModule.hpp>

#include <Parser/ParserPath.hpp>

#include <Scripting/ScriptLanguageRegistrar.hpp>
#include <Scripting/ScriptingService.hpp>

#include <Tests/UnitTest.hpp>

#include "FakeLanguage.hpp"
#include "TestProvider.hpp"

namespace Lumen
{

namespace
{

    /** @brief Plays a language plugin: registers one language when it starts. */
    class FLanguageHost final : public Runtime::FEngineModule
    {
    public:

        FLanguageHost ( Runtime::FEngineBus &InBus, const FStringView InName, Tests::FFakeLanguage &InLanguage ) noexcept
            : FEngineModule( InBus, InName ), Language( InLanguage )
        {
            /* */
        }

        Runtime::TRuntimeResult<void> Registration{};

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Scripting::FScriptLanguageRegistrar Registrar{ GetProviderScope() };
            Registration = Registrar.Register( Language );
            return {};
        }

    private:

        Tests::FFakeLanguage &Language;
    };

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

    /** @brief Plays the console: keeps the commands registered with it and runs them as a line would. */
    class FConsoleStub final : public Runtime::FEngineModule
    {
    public:

        explicit FConsoleStub ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "ConsoleStub" )
        {
            /* */
        }

        [[nodiscard]] Script::TScriptResult<FString> Run ( const FStringView InCommand, const TVector<FString> &InArguments = {} )
        {
            for ( const FEntry &Entry : Commands )
            {
                if ( Entry.Name == InCommand )
                {
                    auto Reply = Entry.Registration.Execute( Entry.Registration.Context, InArguments );
                    if ( not Reply )
                    {
                        return MakeUnexpected( std::move( Reply.Error() ) );
                    }
                    return Reply->Kind == Parser::EValueKind::String ? Reply->Text : FString{};
                }
            }
            return MakeUnexpected(
                Script::FScriptError{ .Code = Script::EScriptErrorCode::UnknownName, .Message = "no such command" } );
        }

        [[nodiscard]] Bool Has ( const FStringView InCommand ) const noexcept
        {
            for ( const FEntry &Entry : Commands )
            {
                if ( Entry.Name == InCommand )
                {
                    return true;
                }
            }
            return false;
        }

        UInt32 Releases = 0U;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Respond( Topics::Console::RegisterCommand, this, &FConsoleStub::OnRegisterCommand );
            Advertise( Topics::Console::UnregisterOwner );
            Subscribe( Topics::Console::UnregisterOwner, this, &FConsoleStub::OnRelease );
            return {};
        }

    private:

        struct FEntry final
        {
            FString Name;
            FConsoleCommandRegistration Registration;
        };

        [[nodiscard]] Runtime::TRuntimeResult<void>
        OnRegisterCommand ( const Runtime::FBusRequestContext &, const FConsoleCommandRegistration &InRegistration ) noexcept
        {
            Commands.push_back( FEntry{ .Name = FString( InRegistration.Name ), .Registration = InRegistration } );
            return {};
        }

        void OnRelease ( const FServiceOwnerRelease & ) noexcept
        {
            ++Releases;
            Commands.clear();
        }

        TVector<FEntry> Commands;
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
            LUMEN_CHECK_HAS_VALUE( Console.OnStart() );
            Scripting = MakeUnique<Scripting::FScriptingModule>( Bus, Config );
            LUMEN_CHECK_HAS_VALUE( Scripting->OnStart() );
            LUMEN_CHECK_HAS_VALUE( Client.OnStart() );
        }

        ~FScriptingFixture ()
        {
            Client.OnStop();
            Scripting->OnStop();
            Console.OnStop();
        }

        Runtime::FEngineBus Bus;
        Runtime::FEngineConfig Config;
        FConsoleStub Console{ Bus };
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
    LUMEN_CHECK_FALSE( Fixture.Console.Has( "script.languages" ) );
    Host.OnStop();
}

LUMEN_TEST( ScriptingModule, TheConsoleListsTheRegisteredLanguages )
{
    FScriptingFixture Fixture;
    LUMEN_CHECK_TRUE( Fixture.Console.Has( "script.languages" ) );

    const auto None = Fixture.Console.Run( "script.languages" );
    LUMEN_CHECK_HAS_VALUE( None );
    LUMEN_CHECK_TRUE( Contains( *None, "no script language" ) );

    Tests::FFakeLanguage Language( "Fake", ".fake" );
    FLanguageHost Host( Fixture.Bus, "ScriptingFake", Language );
    LUMEN_CHECK_HAS_VALUE( Host.OnStart() );

    const auto Listed = Fixture.Console.Run( "script.languages" );
    LUMEN_CHECK_HAS_VALUE( Listed );
    LUMEN_CHECK_TRUE( Contains( *Listed, "Fake" ) );
    LUMEN_CHECK_TRUE( Contains( *Listed, ".fake" ) );
    Host.OnStop();
}

LUMEN_TEST( ScriptingModule, TheConsoleExploresTheApiFromNamespacesDownToASchema )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FScriptingFixture Fixture;
    Tests::FProviderModule Provider( Fixture.Bus );
    LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );

    const auto Namespaces = Fixture.Console.Run( "script.api" );
    LUMEN_CHECK_HAS_VALUE( Namespaces );
    LUMEN_CHECK_TRUE( Contains( *Namespaces, "Tests" ) );
    LUMEN_CHECK_TRUE( Contains( *Namespaces, "3 functions" ) );

    const auto Functions = Fixture.Console.Run( "script.api", { "tests" } );
    LUMEN_CHECK_HAS_VALUE( Functions );
    LUMEN_CHECK_TRUE( Contains( *Functions, "Tests.Double  Request" ) );
    LUMEN_CHECK_TRUE( Contains( *Functions, "Tests.Note  Command" ) );
    LUMEN_CHECK_TRUE( Contains( *Functions, "Tests.Ping  Event" ) );

    const auto Detail = Fixture.Console.Run( "script.api", { "Tests.Double" } );
    LUMEN_CHECK_HAS_VALUE( Detail );
    LUMEN_CHECK_TRUE( Contains( *Detail, "Value" ) );

    const auto Unknown = Fixture.Console.Run( "script.api", { "Nothing.Here" } );
    LUMEN_CHECK_HAS_ERROR( Unknown );
    LUMEN_CHECK_TRUE( Unknown.Error().Code == Script::EScriptErrorCode::UnknownName );

    Provider.OnStop();
}

LUMEN_TEST( ScriptingModule, StoppingTheProviderReleasesItsConsoleCommands )
{
    FScriptingFixture Fixture;
    LUMEN_CHECK_TRUE( Fixture.Console.Has( "script.api" ) );
    Fixture.Scripting->OnStop();
    LUMEN_CHECK_EQ( Fixture.Console.Releases, 1U );
    LUMEN_CHECK_FALSE( Fixture.Console.Has( "script.api" ) );
}

} // namespace Lumen

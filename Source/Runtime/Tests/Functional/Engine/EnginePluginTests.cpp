/**
 * @file EnginePluginTests.cpp
 * @brief Functional tests for the plugin registry, its start order and the plugin config sections.
 */

#include <Engine/EngineModule.hpp>
#include <Engine/EnginePlugin.hpp>
#include <Engine/EnginePluginOrder.hpp>
#include <Engine/EngineRuntime.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    struct FPluginSection
    {
        Int32 Factor  = 1;
        Bool bEnabled = true;
    };

    /** @brief What the last composition did; plugin factories are plain function pointers. */
    struct FPluginLog
    {
        TVector<FString> Starts;
        Bool bProvidersWereUp = false;
        FPluginSection Section;
        Bool bSectionRead = false;
    };

    FPluginLog &PluginLog () noexcept
    {
        static FPluginLog Log;
        return Log;
    }

    /** @brief Restores the empty process-wide registry around each test. */
    struct FPluginRegistryScope
    {
        FPluginRegistryScope () noexcept
        {
            Runtime::ClearEnginePlugins();
            PluginLog() = {};
        }
        ~FPluginRegistryScope () noexcept
        {
            Runtime::ClearEnginePlugins();
        }
    };

    class FRecordingModule final : public Runtime::FEngineModule
    {
    public:

        FRecordingModule ( Runtime::FEngineBus &InBus, const FStringView InName, const Runtime::FEngineConfig &InConfig ) noexcept
            : FEngineModule( InBus, InName ), Config( &InConfig )
        {
            /* */
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            PluginLog().Starts.push_back( FString( GetName() ) );
            if ( GetName() == "Alpha" )
            {
                /** NOTE: Succeeds only once the Input provider has started. */
                PluginLog().bProvidersWereUp = static_cast<Bool>( CaptureInput() );
                ReleaseInputCapture();

                LUMEN_TRY( Runtime::ReadPluginConfig( *Config, GetName(), PluginLog().Section ) );
                PluginLog().bSectionRead = true;
            }
            return {};
        }

    private:

        const Runtime::FEngineConfig *Config = nullptr;
    };

    template <auto InName>
    TUniquePtr<Runtime::FEngineModule> CreateRecording ( Runtime::FEngineBus &InBus,
                                                         const Runtime::FEngineConfig &InConfig ) noexcept
    {
        return MakeUnique<FRecordingModule>( InBus, InName(), InConfig );
    }

    constexpr auto AlphaName = [] () noexcept -> FStringView
    {
        return "Alpha";
    };
    constexpr auto BetaName = [] () noexcept -> FStringView
    {
        return "Beta";
    };
    constexpr auto ClientName = [] () noexcept -> FStringView
    {
        return "Client";
    };

    TUniquePtr<Runtime::FEngineModule> DeclineToCreate ( Runtime::FEngineBus &, const Runtime::FEngineConfig & ) noexcept
    {
        return {};
    }

    [[nodiscard]] Runtime::FEnginePluginDesc Alpha ( const FStringView InDependencies = {} ) noexcept
    {
        return { .Name = "Alpha", .Dependencies = InDependencies, .Create = &CreateRecording<AlphaName> };
    }

    [[nodiscard]] Runtime::FEnginePluginDesc Beta ( const FStringView InDependencies = {} ) noexcept
    {
        return { .Name = "Beta", .Dependencies = InDependencies, .Create = &CreateRecording<BetaName> };
    }

    [[nodiscard]] Runtime::FEngineConfig HeadlessConfig () noexcept
    {
        Runtime::FEngineConfig Config;
        Config.RuntimeConfig.bHeadless = true;
        return Config;
    }

} // namespace

LUMEN_TEST( FEnginePlugin_Order, FollowsDependenciesThenNamesWhateverTheRegistrationOrder )
{
    const Runtime::FEnginePluginDesc Plugins[] = {
        { .Name = "Console", .Dependencies = "Overlay, Audio", .Create = &DeclineToCreate },
        { .Name = "Overlay", .Create = &DeclineToCreate },
        { .Name = "Audio", .Create = &DeclineToCreate },
    };
    const auto Order = Runtime::Internal::OrderEnginePlugins( Plugins );

    LUMEN_CHECK_HAS_VALUE( Order );
    LUMEN_CHECK_EQ( Order->size(), 3ULL );
    LUMEN_CHECK_EQ( ( *Order )[0], 2U );
    LUMEN_CHECK_EQ( ( *Order )[1], 1U );
    LUMEN_CHECK_EQ( ( *Order )[2], 0U );
}

LUMEN_TEST( FEnginePlugin_Order, RefusesDuplicatesMissingDependenciesAndCycles )
{
    const Runtime::FEnginePluginDesc Duplicate[] = { Alpha(), Alpha() };
    const Runtime::FEnginePluginDesc Missing[]   = { Alpha( "Nobody" ) };
    const Runtime::FEnginePluginDesc Cycle[]     = { Alpha( "Beta" ), Beta( "Alpha" ) };
    const Runtime::FEnginePluginDesc Nameless[]  = { { .Name = "Alpha" } };

    LUMEN_CHECK_HAS_ERROR( Runtime::Internal::OrderEnginePlugins( Duplicate ) );
    LUMEN_CHECK_HAS_ERROR( Runtime::Internal::OrderEnginePlugins( Missing ) );
    LUMEN_CHECK_HAS_ERROR( Runtime::Internal::OrderEnginePlugins( Cycle ) );
    LUMEN_CHECK_HAS_ERROR( Runtime::Internal::OrderEnginePlugins( Nameless ) );
}

LUMEN_TEST( FEngineRuntime_Plugins, StartAfterProvidersAndBeforeClientModulesInDependencyOrder )
{
    const FPluginRegistryScope Scope;
    Runtime::RegisterEnginePlugin( Beta( "Alpha" ) );
    Runtime::RegisterEnginePlugin( Alpha() );

    const Runtime::FEngineConfig Config = HeadlessConfig();
    Runtime::FEngineRuntime Engine( Config );
    LUMEN_CHECK_HAS_VALUE( Engine.AddModule( MakeUnique<FRecordingModule>( Engine.GetBus(), ClientName(), Config ) ) );
    LUMEN_CHECK_HAS_VALUE( Engine.Start() );

    LUMEN_CHECK_TRUE( PluginLog().bProvidersWereUp );
    LUMEN_CHECK_EQ( PluginLog().Starts.size(), 3ULL );
    LUMEN_CHECK_EQ( PluginLog().Starts[0], FString( "Alpha" ) );
    LUMEN_CHECK_EQ( PluginLog().Starts[1], FString( "Beta" ) );
    LUMEN_CHECK_EQ( PluginLog().Starts[2], FString( "Client" ) );
}

LUMEN_TEST( FEngineRuntime_Plugins, ADeclinedPluginIsLeftOutAndATakenNameFailsStart )
{
    const FPluginRegistryScope Scope;
    Runtime::RegisterEnginePlugin( { .Name = "Absent", .Create = &DeclineToCreate } );
    {
        Runtime::FEngineRuntime Engine( HeadlessConfig() );
        LUMEN_CHECK_HAS_VALUE( Engine.Start() );
    }

    Runtime::RegisterEnginePlugin( { .Name = "Input", .Create = &DeclineToCreate } );
    Runtime::FEngineRuntime Engine( HeadlessConfig() );
    const auto Started = Engine.Start();
    LUMEN_CHECK_HAS_ERROR( Started );
    LUMEN_CHECK_EQ( Started.Error().Code, Runtime::ERuntimeErrorCode::WiringError );
}

LUMEN_TEST( FEngineRuntime_Plugins, ReadTheirConfigSectionFromStringOrTypedLeaves )
{
    const FPluginRegistryScope Scope;
    Runtime::RegisterEnginePlugin( Alpha() );

    Runtime::FEngineConfig Config = HeadlessConfig();
    LUMEN_CHECK_HAS_VALUE( Parser::FromTOML( "[PluginConfigs.alpha]\nFactor = 7\nbEnabled = \"false\"\n", Config ) );

    Runtime::FEngineRuntime Engine( Config );
    LUMEN_CHECK_HAS_VALUE( Engine.Start() );
    LUMEN_CHECK_TRUE( PluginLog().bSectionRead );
    LUMEN_CHECK_EQ( PluginLog().Section.Factor, 7 );
    LUMEN_CHECK_FALSE( PluginLog().Section.bEnabled );
}

LUMEN_TEST( FEngineRuntime_Plugins, AnUnknownKeyInASectionFailsStartNamingIt )
{
    const FPluginRegistryScope Scope;
    Runtime::RegisterEnginePlugin( Alpha() );

    Runtime::FEngineConfig Config = HeadlessConfig();
    LUMEN_CHECK_HAS_VALUE( Parser::FromTOML( "[PluginConfigs.Alpha]\nFactr = 7\n", Config ) );

    Runtime::FEngineRuntime Engine( Config );
    const auto Started = Engine.Start();
    LUMEN_CHECK_HAS_ERROR( Started );
    LUMEN_CHECK_EQ( Started.Error().Code, Runtime::ERuntimeErrorCode::InvalidDesc );
    LUMEN_CHECK_TRUE( Started.Error().Message.find( "Factr" ) != FString::npos );
}

LUMEN_TEST( FEnginePlugin_Settings, ReadTheSectionOverItsDefaults )
{
    Runtime::FEngineConfig Config = HeadlessConfig();
    LUMEN_CHECK_HAS_VALUE( Parser::FromTOML( "[PluginConfigs.alpha]\nFactor = 7\n", Config ) );

    const Runtime::TPluginSettings<FPluginSection> Settings( Config, "Alpha" );
    LUMEN_CHECK_HAS_VALUE( Settings.GetStatus() );
    LUMEN_CHECK_EQ( Settings->Factor, 7 );
    LUMEN_CHECK_TRUE( ( *Settings ).bEnabled );
}

LUMEN_TEST( FEnginePlugin_Settings, KeepTheirErrorUntilTheModuleStarts )
{
    Runtime::FEngineConfig Config = HeadlessConfig();
    LUMEN_CHECK_HAS_VALUE( Parser::FromTOML( "[PluginConfigs.Alpha]\nFactr = 7\n", Config ) );

    const Runtime::TPluginSettings<FPluginSection> Settings( Config, "Alpha" );
    LUMEN_CHECK_HAS_ERROR( Settings.GetStatus() );
    LUMEN_CHECK_TRUE( Settings.GetStatus().Error().Message.find( "Factr" ) != FString::npos );
}

} // namespace Lumen

/**
 * @file EngineModuleRegistrationTests.cpp
 * @brief Functional tests for provider registrations tracked by FEngineModule and released on stop.
 */

#include <Engine/Modules/EngineInputModule.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    struct FRegisterThing final
    {
        /* */
    };

    inline constexpr Runtime::TBusRequestTopic<FRegisterThing, Runtime::TRuntimeResult<void>> RegisterThing{
        .Name = "Tests.RegisterThing" };
    inline constexpr Runtime::TBusCommandTopic<FServiceOwnerRelease> UnregisterThings{ .Name = "Tests.UnregisterThings" };

    class FThingProvider final : public Runtime::FEngineModule
    {
    public:

        explicit FThingProvider ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Things" )
        {
            /* */
        }

        UInt32 RegisterCount = 0U;
        TVector<FString> Released;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Respond( RegisterThing, this, &FThingProvider::OnRegister );
            Subscribe( UnregisterThings, this, &FThingProvider::OnUnregister );
            return {};
        }

    private:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnRegister ( const Runtime::FBusRequestContext &,
                                                                 const FRegisterThing & ) noexcept
        {
            ++RegisterCount;
            return {};
        }

        void OnUnregister ( const FServiceOwnerRelease &InOwner ) noexcept
        {
            Released.push_back( InOwner.Owner );
        }
    };

    class FThingClient final : public Runtime::FEngineModule
    {
    public:

        FThingClient ( Runtime::FEngineBus &InBus, const Runtime::EBusTopicNeed InNeed, const Bool bInFail = false ) noexcept
            : FEngineModule( InBus, "Client" ), Need( InNeed ), bFail( bInFail )
        {
            /* */
        }

        using FEngineModule::AdoptSubscription;

        Runtime::TRuntimeResult<Bool> First{ false };

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            First = RegisterWithProvider( RegisterThing, FRegisterThing{}, UnregisterThings, Need );
            if ( First and *First )
            {
                LUMEN_EXPECT( Second, RegisterWithProvider( RegisterThing, FRegisterThing{}, UnregisterThings, Need ) );
                LUMEN_UNUSED const Bool bSecond = Second;
            }
            if ( bFail )
            {
                return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidDesc, "Asked." );
            }
            return {};
        }

    private:

        Runtime::EBusTopicNeed Need;
        Bool bFail = false;
    };

    /** @brief A provider that registers with itself, as the console does for its builtins. */
    class FSelfProvider final : public Runtime::FEngineModule
    {
    public:

        explicit FSelfProvider ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Self" )
        {
            /* */
        }

        TVector<FString> Released;
        UInt32 EarlyReleases = 0U;
        UInt32 RegisterCount = 0U;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Respond( RegisterThing, this, &FSelfProvider::OnRegister );
            Subscribe( UnregisterThings, this, &FSelfProvider::OnUnregister );
            LUMEN_TRY(
                RegisterWithProvider( RegisterThing, FRegisterThing{}, UnregisterThings, Runtime::EBusTopicNeed::Required ) );
            return {};
        }

        void OnStopImpl () noexcept override
        {
            GetProviderScope().Release( UnregisterThings );
            EarlyReleases = static_cast<UInt32>( Released.size() );
            GetProviderScope().Release( UnregisterThings );
        }

    private:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnRegister ( const Runtime::FBusRequestContext &,
                                                                 const FRegisterThing & ) noexcept
        {
            ++RegisterCount;
            return {};
        }

        void OnUnregister ( const FServiceOwnerRelease &InOwner ) noexcept
        {
            Released.push_back( InOwner.Owner );
        }
    };

    struct FTickCounter final
    {
        void OnTick ( const Runtime::FBusFrameTick & ) noexcept
        {
            ++Count;
        }

        UInt32 Count = 0U;
    };

    inline constexpr Runtime::TBusEventTopic<Runtime::FBusFrameTick> Tick{ .Name = "Tests.Tick" };

    inline constexpr EKeys::Type ResetKeys[] = { EKeys::R };

    inline constexpr FInputButtonAction ResetAction{ .Name = "Tests.Reset", .Keys = ResetKeys };
    inline constexpr FInputButtonAction ResetActionOtherCase{ .Name = "tests.reset", .Keys = ResetKeys };

    class FButtonClient final : public Runtime::FEngineModule
    {
    public:

        FButtonClient ( Runtime::FEngineBus &InBus, const FStringView InName, const FInputButtonAction &InAction ) noexcept
            : FEngineModule( InBus, InName ), Action( &InAction )
        {
            /* */
        }

        Runtime::TRuntimeResult<void> SubscribeResult{};

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            SubscribeResult = Subscribe( *Action, this, &FButtonClient::OnPress );
            return {};
        }

    private:

        void OnPress () noexcept
        {
            /* */
        }

        const FInputButtonAction *Action = nullptr;
    };

} // namespace

LUMEN_TEST( FEngineModule_ProviderRegistration, ReleasesOncePerProviderTopicOnStop )
{
    Runtime::FEngineBus Bus;
    FThingProvider Provider{ Bus };
    LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );

    {
        FThingClient Client{ Bus, Runtime::EBusTopicNeed::Required };
        LUMEN_CHECK_HAS_VALUE( Client.OnStart() );
        LUMEN_CHECK_HAS_VALUE( Client.First );
        LUMEN_CHECK_TRUE( *Client.First );
        LUMEN_CHECK_EQ( Provider.RegisterCount, 2U );
        LUMEN_CHECK_EQ( Provider.Released.size(), 0ULL );
    }

    LUMEN_CHECK_EQ( Provider.Released.size(), 1ULL );
    LUMEN_CHECK_TRUE( Provider.Released[0ULL] == "Client" );
}

LUMEN_TEST( FEngineModule_ProviderRegistration, AProviderCanReleaseItsOwnRegistrationsBeforeItsSubscriptionsGo )
{
    Runtime::FEngineBus Bus;
    FSelfProvider Provider{ Bus };
    LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );
    LUMEN_CHECK_EQ( Provider.Released.size(), 0ULL );

    Provider.OnStop();
    LUMEN_CHECK_EQ( Provider.EarlyReleases, 1U );
    LUMEN_CHECK_EQ( Provider.Released.size(), 1ULL );
    LUMEN_CHECK_TRUE( Provider.Released[0ULL] == "Self" );
}

LUMEN_TEST( FEngineModule_ProviderRegistration, FailedStartReleases )
{
    Runtime::FEngineBus Bus;
    FThingProvider Provider{ Bus };
    LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );

    FThingClient Client{ Bus, Runtime::EBusTopicNeed::Required, true };
    LUMEN_CHECK_HAS_ERROR( Client.OnStart() );
    LUMEN_CHECK_EQ( Provider.Released.size(), 1ULL );

    Client.OnStop();
    LUMEN_CHECK_EQ( Provider.Released.size(), 1ULL );
}

LUMEN_TEST( FEngineModule_ProviderRegistration, MissingProviderDegradesOnlyWhenOptional )
{
    Runtime::FEngineBus Bus;

    FThingClient Optional{ Bus, Runtime::EBusTopicNeed::Optional };
    LUMEN_CHECK_HAS_VALUE( Optional.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Optional.First );
    LUMEN_CHECK_FALSE( *Optional.First );

    FThingClient Required{ Bus, Runtime::EBusTopicNeed::Required };
    LUMEN_CHECK_HAS_VALUE( Required.OnStart() );
    LUMEN_CHECK_HAS_ERROR( Required.First );
    LUMEN_CHECK_TRUE( Required.First.Error().Message.find( "Tests.RegisterThing" ) != FString::npos );
}

LUMEN_TEST( FEngineModule_AdoptedSubscription, DetachedOnStopAndRefusedAfter )
{
    Runtime::FEngineBus Bus;
    Bus.Advertise( Tick, "Test" );
    FThingClient Client{ Bus, Runtime::EBusTopicNeed::Optional };
    LUMEN_CHECK_HAS_VALUE( Client.OnStart() );

    FTickCounter Counter;
    Client.AdoptSubscription( Bus.Subscribe<&FTickCounter::OnTick>( Tick, &Counter, "Client" ) );
    Bus.Publish( Tick, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_EQ( Counter.Count, 1U );

    Client.OnStop();
    Client.AdoptSubscription( Bus.Subscribe<&FTickCounter::OnTick>( Tick, &Counter, "Client" ) );
    Bus.Publish( Tick, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_EQ( Counter.Count, 1U );
}

LUMEN_TEST( FInputActions_Collision, CaseOnlyVariantIsRefusedNamingBothSpellings )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineConfig Config;
    Runtime::FEngineInputModule Input{ Bus, Config };
    LUMEN_CHECK_HAS_VALUE( Input.OnStart() );

    FButtonClient Alpha{ Bus, "Alpha", ResetAction };
    FButtonClient Beta{ Bus, "Beta", ResetActionOtherCase };
    LUMEN_CHECK_HAS_VALUE( Alpha.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Alpha.SubscribeResult );
    LUMEN_CHECK_HAS_VALUE( Beta.OnStart() );

    LUMEN_CHECK_HAS_ERROR( Beta.SubscribeResult );
    LUMEN_CHECK_TRUE( Beta.SubscribeResult.Error().Message.find( "Tests.Reset" ) != FString::npos );
    LUMEN_CHECK_TRUE( Beta.SubscribeResult.Error().Message.find( "tests.reset" ) != FString::npos );
}

} // namespace Lumen

/**
 * @file WorldServiceTests.cpp
 * @brief Functional tests for World service scheduling, shared leases and deferred destruction.
 */

#include <Actor/Actor.hpp>
#include <Actor/ActorRegistry.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>
#include <Services/WorldServiceTestAccess.hpp>
#include <Tests/UnitTest.hpp>
#include <World/SpatialActor.hpp>

#include <limits>
#include <type_traits>
#include <utility>

namespace Lumen
{

namespace
{
    class FIngressProbeActor final : public AActor
    {
        LUMEN_ACTOR_BODY ( FIngressProbeActor );

    public:

        FIngressProbeActor ( const FActorId InId, TVector<UInt32> *const InOrder, const UInt32 InMarker ) noexcept
            : AActor( InId ), Order( InOrder ), Marker( InMarker )
        {
        }

        void Receive ( const FMessage & ) noexcept override
        {
            Order->push_back( Marker );
        }

    private:

        TVector<UInt32> *Order = nullptr;
        UInt32 Marker          = 0U;
    };

    class FWorldStorageProbeActor final : public AActor
    {
        LUMEN_ACTOR_BODY ( FWorldStorageProbeActor );

    public:

        FWorldStorageProbeActor ( const FActorId InId, Bool *const InDestroyed ) noexcept
            : AActor( InId ), Destroyed( InDestroyed )
        {
        }

        ~FWorldStorageProbeActor () noexcept override
        {
            *Destroyed = true;
        }

        void Receive ( const FMessage & ) noexcept override
        {
            /* */
        }

    private:

        Bool *Destroyed = nullptr;
    };

    struct FTypedProbePayload final
    {
        LUMEN_ACTOR_MESSAGE( "Tests.Runtime.TypedProbe", 1 )

        UInt32 Value = 0U;
    };

    /** @brief Routed payload whose sentinel value 13 is refused by dispatch-time IsValid. */
    struct FRoutedProbePayload final
    {
        LUMEN_ACTOR_MESSAGE( "Tests.Runtime.RoutedProbe", 1 )

        UInt32 Value = 0U;

        [[nodiscard]] constexpr Bool IsValid () const noexcept
        {
            return Value != 13U;
        }
    };

    inline constexpr Runtime::TBusCommandTopic<FRoutedProbePayload> RouteProbeTopic{ .Name = "Tests.Runtime.RouteProbe" };

    /** @brief Event emitted by the typed probe on every routed payload it accepts. */
    struct FProbeChangedEvent final
    {
        LUMEN_ACTOR_EVENT( "Tests.Runtime.ProbeChanged" )

        UInt32 Total = 0U;
    };

    inline constexpr Runtime::TBusEventTopic<FProbeChangedEvent> RelayLatestTopic{
        .Name      = "Tests.Runtime.ProbeChangedLatest",
        .Retention = Runtime::EBusTopicRetention::Latest,
    };
    inline constexpr Runtime::TBusEventTopic<FProbeChangedEvent> RelayNoneTopic{
        .Name      = "Tests.Runtime.ProbeChangedOrdered",
        .Retention = Runtime::EBusTopicRetention::None,
    };
    inline constexpr Runtime::TBusEventTopic<FProbeChangedEvent> RelayLateTopic{
        .Name      = "Tests.Runtime.ProbeChangedLate",
        .Retention = Runtime::EBusTopicRetention::Latest,
    };

    struct FChangedReceiver
    {
        TVector<UInt32> Totals;

        void Receive ( const FProbeChangedEvent &InEvent ) noexcept
        {
            Totals.push_back( InEvent.Total );
        }
    };

    class FRouteProbeModule;

    class FTypedSpatialProbeActor final : public TSpatialActor<FTypedSpatialProbeActor>
    {
    public:

        using Messages = TMessageList<FTypedProbePayload, FRoutedProbePayload>;
        using Events   = TEventList<FProbeChangedEvent>;

        FTypedSpatialProbeActor ( const FActorContext &InContext, TAtomic<UInt32> *const InCount ) noexcept
            : TSpatialActor( InContext ), Count( InCount )
        {
        }

        void Handle ( const FTypedProbePayload & ) noexcept
        {
            Count->fetch_add( 1U, std::memory_order_relaxed );
        }

        void Handle ( const FRoutedProbePayload &InPayload ) noexcept
        {
            Count->fetch_add( 1U, std::memory_order_relaxed );
            Emit( FProbeChangedEvent{ .Total = InPayload.Value } );
        }

    private:

        TAtomic<UInt32> *Count = nullptr;
    };

    static_assert( std::is_copy_constructible_v<FWorldHandle> );
    static_assert( std::is_copy_assignable_v<FWorldHandle> );
    static_assert( std::is_nothrow_move_constructible_v<FWorldHandle> );
    static_assert( std::is_nothrow_destructible_v<FWorldHandle> );
    static_assert( not std::is_copy_constructible_v<FWorldOwner> );
    static_assert( not std::is_copy_assignable_v<FWorldOwner> );
    static_assert( std::is_nothrow_move_constructible_v<FWorldOwner> );
    static_assert( std::is_nothrow_move_assignable_v<FWorldOwner> );
    static_assert( std::is_nothrow_destructible_v<FWorldOwner> );
    static_assert( noexcept( std::declval<FWorldHandle &>().Reset() ) );
    static_assert( noexcept( std::declval<FWorldOwner &>().Reset() ) );

    /** @brief Module probe exercising Route on the routed-probe command topic. */
    class FRouteProbeModule final : public Runtime::FEngineModule
    {
    public:

        explicit FRouteProbeModule ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "RouteProbe" )
        {
            /* */
        }

        void AdvertiseRoute () noexcept
        {
            Advertise( RouteProbeTopic );
        }

        void RegisterRoute ( const TActorRef<FTypedSpatialProbeActor> &InActor ) noexcept
        {
            Route( RouteProbeTopic, InActor );
        }

        void SendRoute ( const FRoutedProbePayload &InPayload ) noexcept
        {
            Send( RouteProbeTopic, InPayload );
        }

        void RegisterRelayLatest ( const TActorRef<FTypedSpatialProbeActor> &InActor ) noexcept
        {
            Relay( InActor, RelayLatestTopic );
        }

        void RegisterRelayNone ( const TActorRef<FTypedSpatialProbeActor> &InActor ) noexcept
        {
            Relay( InActor, RelayNoneTopic );
        }

        void RegisterRelayLate ( const TActorRef<FTypedSpatialProbeActor> &InActor ) noexcept
        {
            Relay( InActor, RelayLateTopic );
        }

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            return {};
        }
    };

    /* */

    /** @brief Relay subscriber that creates a second world on its first event. */
    struct FWorldCreatingReceiver
    {
        TVector<UInt32> Totals;
        Runtime::FEngineBus *Bus = nullptr;
        FWorldOwner SecondWorld;
        Bool bCreated = false;

        void Receive ( const FProbeChangedEvent &InEvent ) noexcept
        {
            Totals.push_back( InEvent.Total );
            if ( not bCreated )
            {
                bCreated     = true;
                auto Created = Bus->Request( Topics::World::Create, FWorldDesc{ .MaxActors = 1ULL } );
                if ( Created and *Created )
                {
                    SecondWorld = std::move( **Created );
                }
            }
        }
    };

    /** @brief Module whose relay handler stops the module itself during the Latest replay. */
    class FStoppingRelayModule final : public Runtime::FEngineModule
    {
    public:

        explicit FStoppingRelayModule ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "StoppingRelay" )
        {
            /* */
        }

        void RegisterRelayAndSubscribe ( const TActorRef<FTypedSpatialProbeActor> &InActor ) noexcept
        {
            Subscribe( RelayLateTopic, this, &FStoppingRelayModule::OnValue, Runtime::EBusTopicNeed::Optional );
            Relay( InActor, RelayLateTopic );
        }

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            return {};
        }

        UInt32 ReceivedCount = 0U;

    private:

        void OnValue ( const FProbeChangedEvent & ) noexcept
        {
            ++ReceivedCount;
            OnStop();
        }
    };

    /* */

    /** @brief Relay subscriber that sends one routed command back on its first event. */
    struct FSendBackReceiver
    {
        TVector<UInt32> Totals;
        FRouteProbeModule *Probe = nullptr;
        Bool bSentBack           = false;

        void Receive ( const FProbeChangedEvent &InEvent ) noexcept
        {
            Totals.push_back( InEvent.Total );
            if ( not bSentBack )
            {
                bSentBack = true;
                Probe->SendRoute( FRoutedProbePayload{ .Value = 7U } );
            }
        }
    };

    /* */

    [[nodiscard]] FWorldDesc MakeWorldDesc () noexcept
    {
        return FWorldDesc{ .MaxActors = 1ULL };
    }

    [[nodiscard]] FWorldOwner CreateWorld ( Runtime::FEngineBus &InBus, const UInt32 InMaxActors = 1U )
    {
        FWorldDesc Desc = MakeWorldDesc();
        Desc.MaxActors  = InMaxActors;
        auto Created    = InBus.Request( Topics::World::Create, Desc );
        LUMEN_CHECK_HAS_VALUE( Created );
        LUMEN_CHECK_HAS_VALUE( *Created );
        return std::move( **Created );
    }

    /** @brief The answer to a request sent by the module named InCaller. */
    template <typename TRequest, typename TReply>
    [[nodiscard]] TReply Ask ( Runtime::FEngineBus &InBus,
                               const FStringView InCaller,
                               const Runtime::TBusRequestTopic<TRequest, TReply> &InTopic,
                               const TRequest &InRequest )
    {
        auto Reply = InBus.Request( InTopic, InRequest, Runtime::FBusRequestContext{ .Caller = InCaller } );
        LUMEN_CHECK_HAS_VALUE( Reply );
        return std::move( *Reply );
    }

    struct FTickFailureRecorder final
    {
        TVector<EWorldTickError> TickFailedErrors;
        UInt32 ExitCount = 0U;

        void OnTickFailed ( const EWorldTickError &InError ) noexcept
        {
            TickFailedErrors.push_back( InError );
        }

        void OnExit ( const Runtime::FBusExitRequested & ) noexcept
        {
            ++ExitCount;
        }
    };
} // namespace

LUMEN_TEST( FWorldService_Tick, AppliesIngressInStableOrderAndClearsJournal )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner First  = CreateWorld( Bus );
    FWorldOwner Second = CreateWorld( Bus );
    TVector<UInt32> Order;
    auto FirstActor = Runtime::Internal::FWorldServiceTestAccess::GetWorld( First )->SpawnActor<FIngressProbeActor>( &Order, 1U );
    auto SecondActor =
        Runtime::Internal::FWorldServiceTestAccess::GetWorld( Second )->SpawnActor<FIngressProbeActor>( &Order, 2U );
    LUMEN_CHECK_HAS_VALUE( FirstActor );
    LUMEN_CHECK_HAS_VALUE( SecondActor );

    const FMessage Message = FMessage::Make( 1U, InvalidActorId, 0U );
    LUMEN_CHECK_HAS_VALUE( Second.Post( ( *SecondActor )->GetId(), Message ) );
    LUMEN_CHECK_HAS_VALUE( First.Post( ( *FirstActor )->GetId(), Message ) );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    LUMEN_CHECK_EQ( Order.size(), 2ULL );
    LUMEN_CHECK_EQ( Order[0], 1U );
    LUMEN_CHECK_EQ( Order[1], 2U );
    LUMEN_CHECK_EQ( First.GetLastCompletedFrame(), 1ULL );
    LUMEN_CHECK_EQ( Second.GetLastCompletedFrame(), 1ULL );
    LUMEN_CHECK_EQ( Runtime::Internal::FWorldServiceTestAccess::GetJournal( First )->GetRecordCount(), 0ULL );
    LUMEN_CHECK_EQ( Runtime::Internal::FWorldServiceTestAccess::GetJournal( Second )->GetRecordCount(), 0ULL );
}

LUMEN_TEST( FWorldHandle_Copy, CopiesShareStorageWithoutOwningLifecycle )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner  = CreateWorld( Bus );
    FWorldHandle First = Owner;
    FWorldHandle Second;
    Second = First;
    LUMEN_CHECK_TRUE( Runtime::Internal::FWorldServiceTestAccess::GetWorld( First ) ==
                      Runtime::Internal::FWorldServiceTestAccess::GetWorld( Second ) );

    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_EQ( Owner.GetLastCompletedFrame(), 1ULL );
    LUMEN_CHECK_EQ( First.GetLastCompletedFrame(), 1ULL );
    LUMEN_CHECK_EQ( Second.GetLastCompletedFrame(), 1ULL );

    First.Reset();
    LUMEN_CHECK_TRUE( Owner.IsValid() );
    LUMEN_CHECK_TRUE( Second.IsValid() );
    Second.Reset();
    LUMEN_CHECK_TRUE( Owner.IsValid() );
}

LUMEN_TEST( FWorldOwner_Reset, ClosesOperationsButRetainsFrameStorage )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner         = CreateWorld( Bus );
    FWorldHandle First        = Owner;
    const FWorldHandle Second = First;
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    Owner.Reset();

    LUMEN_CHECK_FALSE( First.IsValid() );
    LUMEN_CHECK_FALSE( Second.IsValid() );
    LUMEN_CHECK_TRUE( Runtime::Internal::FWorldServiceTestAccess::GetWorld( First ) != nullptr );
    LUMEN_CHECK_TRUE( Runtime::Internal::FWorldServiceTestAccess::GetJournal( Second ) == nullptr );
    LUMEN_CHECK_EQ( First.GetLastCompletedFrame(), 1ULL );
    LUMEN_CHECK_EQ( Second.GetLastCompletedFrame(), 1ULL );

    const auto Posted = First.Post( InvalidActorId, FMessage::Make( 1U, InvalidActorId, 0U ) );
    LUMEN_CHECK_HAS_ERROR( Posted );
    LUMEN_CHECK_EQ( Posted.Error(), EWorldPostError::WorldClosed );

    FWorldHandle Empty;
    const auto EmptyPosted = Empty.Post( InvalidActorId, FMessage::Make( 1U, InvalidActorId, 0U ) );
    LUMEN_CHECK_HAS_ERROR( EmptyPosted );
    LUMEN_CHECK_EQ( EmptyPosted.Error(), EWorldPostError::InvalidHandle );
}

LUMEN_TEST( FWorldOwner_MoveAssignment, ClosesThePreviouslyOwnedWorld )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );

    FWorldOwner FirstOwner   = CreateWorld( Bus );
    FWorldOwner SecondOwner  = CreateWorld( Bus );
    FWorldHandle FirstLease  = FirstOwner;
    FWorldHandle SecondLease = SecondOwner;

    FirstOwner = std::move( SecondOwner );
    LUMEN_CHECK_FALSE( FirstLease.IsValid() );
    LUMEN_CHECK_TRUE( SecondLease.IsValid() );
    LUMEN_CHECK_TRUE( FirstOwner.IsValid() );
    LUMEN_CHECK_FALSE( SecondOwner.IsValid() );
}

LUMEN_TEST( FWorldHandle_Lifetime, SupportsOwnerAndCopyDestructionOrders )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );

    {
        FWorldOwner Owner = CreateWorld( Bus );
        {
            const FWorldHandle Copy = Owner;
            LUMEN_CHECK_TRUE( Copy.IsValid() );
        }
        LUMEN_CHECK_TRUE( Owner.IsValid() );
        Owner.Reset();
    }

    FWorldHandle External;
    {
        FWorldOwner Owner = CreateWorld( Bus );
        External          = Owner;
        Owner.Reset();
        LUMEN_CHECK_FALSE( External.IsValid() );
    }
    LUMEN_CHECK_EQ( External.GetLastCompletedFrame(), 0ULL );
    External.Reset();
}

LUMEN_TEST( FWorldOwner_Reset, ProviderDrainsRetainedStorageAfterLastLease )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    Bool bDestroyed   = false;
    FWorldOwner Owner = CreateWorld( Bus );
    {
        FWorld *const World = Runtime::Internal::FWorldServiceTestAccess::GetWorld( Owner );
        LUMEN_CHECK_TRUE( World != nullptr );
        auto Actor = World->SpawnActor<FWorldStorageProbeActor>( &bDestroyed );
        LUMEN_CHECK_HAS_VALUE( Actor );
    }
    FWorldHandle Retained = Owner;

    Owner.Reset();
    LUMEN_CHECK_FALSE( bDestroyed );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_FALSE( bDestroyed );

    Retained.Reset();
    LUMEN_CHECK_FALSE( bDestroyed );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_TRUE( bDestroyed );
}

LUMEN_TEST( FWorldHandle_Reset, ProviderStopInvalidatesExternalHandle )
{
    Runtime::FEngineBus Bus;
    TUniquePtr<Runtime::FEngineWorldModule> Module = MakeUnique<Runtime::FEngineWorldModule>( Bus );
    LUMEN_CHECK_HAS_VALUE( Module->OnStart() );
    FWorldOwner Owner  = CreateWorld( Bus );
    FWorldHandle World = Owner;

    Module->OnStop();
    LUMEN_CHECK_FALSE( World.IsValid() );
    LUMEN_CHECK_TRUE( Runtime::Internal::FWorldServiceTestAccess::GetWorld( World ) != nullptr );
    const auto Posted = World.Post( InvalidActorId, FMessage::Make( 1U, InvalidActorId, 0U ) );
    LUMEN_CHECK_HAS_ERROR( Posted );
    LUMEN_CHECK_EQ( Posted.Error(), EWorldPostError::WorldClosed );
}

LUMEN_TEST( FWorldHandle_Lifetime, ExternalLeaseCanOutliveProviderAndOwner )
{
    FWorldHandle External;
    {
        Runtime::FEngineBus Bus;
        TUniquePtr<Runtime::FEngineWorldModule> Module = MakeUnique<Runtime::FEngineWorldModule>( Bus );
        LUMEN_CHECK_HAS_VALUE( Module->OnStart() );
        FWorldOwner Owner = CreateWorld( Bus );
        External          = Owner;

        Module.Reset();
        LUMEN_CHECK_FALSE( External.IsValid() );
        LUMEN_CHECK_FALSE( Owner.IsValid() );
        Owner.Reset();
        LUMEN_CHECK_EQ( External.GetLastCompletedFrame(), 0ULL );
    }

    const auto Posted = External.Post( InvalidActorId, FMessage::Make( 1U, InvalidActorId, 0U ) );
    LUMEN_CHECK_HAS_ERROR( Posted );
    LUMEN_CHECK_EQ( Posted.Error(), EWorldPostError::WorldClosed );
    External.Reset();
}

LUMEN_TEST( TActorRef_Post, DeliversTypedMessagesAtTheNextTick )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );

    TAtomic<UInt32> ReceivedCount{ 0U };

    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &ReceivedCount );

    LUMEN_CHECK_HAS_VALUE( SpawnedRef );
    LUMEN_CHECK_TRUE( SpawnedRef->IsValid() );

    /**
     * INFO: The descriptive spawn registered the spatial actor with the identity transform.
     */
    const FSpatialCommittedView Committed =
        Runtime::Internal::FWorldServiceTestAccess::GetWorld( Owner )->GetSpatialRegistry().GetCommittedView();

    LUMEN_CHECK_EQ( Committed.EntityIDs.size(), 1ULL );
    LUMEN_CHECK_EQ( Committed.EntityIDs[0ULL], SpawnedRef->GetId() );

    LUMEN_CHECK_HAS_VALUE( SpawnedRef->Post( FTypedProbePayload{ .Value = 1U } ) );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_EQ( ReceivedCount.load( std::memory_order_relaxed ), 1U );

    SpawnedRef->Tell( FTypedProbePayload{ .Value = 2U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_EQ( ReceivedCount.load( std::memory_order_relaxed ), 2U );
}

LUMEN_TEST( TActorRef_Post, StaleReferencePostsAtTransportAndDeadLettersAtTick )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );

    TAtomic<UInt32> ReceivedCount{ 0U };

    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &ReceivedCount );

    LUMEN_CHECK_HAS_VALUE( SpawnedRef );
    LUMEN_CHECK_HAS_VALUE( Runtime::Internal::FWorldServiceTestAccess::GetWorld( Owner )->DestroyActor( SpawnedRef->GetId() ) );

    const UInt64 StaleBefore = Internal::FActorRegistry::GetDeadLetterCount( EActorSendError::StaleActor );

    /**
     * INFO: Transport success is journaling only; the stale delivery dead-letters at the tick.
     */
    LUMEN_CHECK_HAS_VALUE( SpawnedRef->Post( FTypedProbePayload{ .Value = 1U } ) );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    LUMEN_CHECK_EQ( ReceivedCount.load( std::memory_order_relaxed ), 0U );
    LUMEN_CHECK_EQ( Internal::FActorRegistry::GetDeadLetterCount( EActorSendError::StaleActor ), StaleBefore + 1ULL );
}

LUMEN_TEST( TActorRef_Post, ClosedAndEmptyWorldsReject )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );

    const TActorRef<FTypedSpatialProbeActor> EmptyRef;
    const auto EmptyPosted = EmptyRef.Post( FTypedProbePayload{ .Value = 1U } );

    LUMEN_CHECK_HAS_ERROR( EmptyPosted );
    LUMEN_CHECK_EQ( EmptyPosted.Error(), EWorldPostError::InvalidHandle );

    FWorldOwner Owner = CreateWorld( Bus );

    TAtomic<UInt32> ReceivedCount{ 0U };

    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &ReceivedCount );

    LUMEN_CHECK_HAS_VALUE( SpawnedRef );

    Owner.Reset();

    const auto ClosedPosted = SpawnedRef->Post( FTypedProbePayload{ .Value = 1U } );

    LUMEN_CHECK_HAS_ERROR( ClosedPosted );
    LUMEN_CHECK_EQ( ClosedPosted.Error(), EWorldPostError::WorldClosed );

    /**
     * INFO: Tell on a closed world logs terminally and returns: no crash, no delivery.
     */
    SpawnedRef->Tell( FTypedProbePayload{ .Value = 1U } );
    LUMEN_CHECK_EQ( ReceivedCount.load( std::memory_order_relaxed ), 0U );
}

LUMEN_TEST( FEngineModule_Route, JournalsRoutedCommandForNextTick )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );

    TAtomic<UInt32> ReceivedCount{ 0U };
    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &ReceivedCount );
    LUMEN_CHECK_HAS_VALUE( SpawnedRef );

    LUMEN_CHECK_EQ( SpawnedRef->GetWorldId(), Runtime::Internal::FWorldServiceTestAccess::GetWorld( Owner )->GetWorldId() );
    LUMEN_CHECK_NOT_EQ( SpawnedRef->GetWorldId(), 0ULL );
    LUMEN_CHECK_EQ( TActorRef<FTypedSpatialProbeActor>{}.GetWorldId(), 0ULL );

    FRouteProbeModule Probe( Bus );
    Probe.AdvertiseRoute();
    Probe.RegisterRoute( *SpawnedRef );

    Probe.SendRoute( FRoutedProbePayload{ .Value = 1U } );

    /**
     * INFO: Routing is journaling for the next tick, never synchronous dispatch:
     *       nothing reaches Handle before the world tick runs.
     */
    LUMEN_CHECK_EQ( ReceivedCount.load( std::memory_order_relaxed ), 0U );

    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    LUMEN_CHECK_EQ( ReceivedCount.load( std::memory_order_relaxed ), 1U );
    LUMEN_CHECK_HAS_VALUE( Bus.Validate() );
}

LUMEN_TEST( FEngineModule_Route, InvalidPayloadRejectedAtDispatchNotAtRouting )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );
    TAtomic<UInt32> ReceivedCount{ 0U };
    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &ReceivedCount );
    LUMEN_CHECK_HAS_VALUE( SpawnedRef );

    FRouteProbeModule Probe( Bus );
    Probe.RegisterRoute( *SpawnedRef );

    /**
     * INFO: The sentinel value fails IsValid: routing journals it untouched (journal
     *       determinism) and the typed dispatch rejects it before Handle at the tick.
     */
    Probe.SendRoute( FRoutedProbePayload{ .Value = 13U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    LUMEN_CHECK_EQ( ReceivedCount.load( std::memory_order_relaxed ), 0U );
}

LUMEN_TEST( FEngineModule_Route, StopsRoutingAfterModuleStop )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );
    TAtomic<UInt32> ReceivedCount{ 0U };
    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &ReceivedCount );
    LUMEN_CHECK_HAS_VALUE( SpawnedRef );

    FRouteProbeModule Probe( Bus );
    Probe.RegisterRoute( *SpawnedRef );

    Probe.SendRoute( FRoutedProbePayload{ .Value = 1U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_EQ( ReceivedCount.load( std::memory_order_relaxed ), 1U );

    Probe.OnStop();
    Probe.SendRoute( FRoutedProbePayload{ .Value = 2U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    LUMEN_CHECK_EQ( ReceivedCount.load( std::memory_order_relaxed ), 1U );
    LUMEN_CHECK_EQ( Bus.GetDroppedCommandCount( RouteProbeTopic.Name ), 1ULL );
}

LUMEN_TEST( FEngineModule_Relay, PublishesAfterTickOnGameThread )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );
    TAtomic<UInt32> Count{ 0U };
    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &Count );
    LUMEN_CHECK_HAS_VALUE( SpawnedRef );

    FRouteProbeModule Probe( Bus );
    Probe.RegisterRelayLatest( *SpawnedRef );

    FChangedReceiver Receiver;
    FSubscription Subscription =
        Bus.Subscribe<&FChangedReceiver::Receive>( RelayLatestTopic, &Receiver, "Test", Runtime::EBusTopicNeed::Optional );

    SpawnedRef->Tell( FRoutedProbePayload{ .Value = 5U } );

    LUMEN_CHECK_EQ( Receiver.Totals.size(), 0ULL );

    /**
     * INFO: The world provider dispatches relays right after the successful tick (and after
     *       the journal clear), so the publication lands inside this same Frame.Update, with
     *       no subscriber ever running inside actor code.
     */
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    LUMEN_CHECK_EQ( Receiver.Totals.size(), 1ULL );
    LUMEN_CHECK_EQ( Receiver.Totals[0ULL], 5U );
}

LUMEN_TEST( FEngineModule_Relay, CoalescesLatestAndPreservesOrderWithoutRetention )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );
    TAtomic<UInt32> Count{ 0U };
    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &Count );
    LUMEN_CHECK_HAS_VALUE( SpawnedRef );

    FRouteProbeModule Probe( Bus );
    Probe.RegisterRelayLatest( *SpawnedRef );
    Probe.RegisterRelayNone( *SpawnedRef );

    FChangedReceiver LatestReceiver;
    FChangedReceiver OrderedReceiver;
    FSubscription LatestSubscription =
        Bus.Subscribe<&FChangedReceiver::Receive>( RelayLatestTopic, &LatestReceiver, "Test", Runtime::EBusTopicNeed::Optional );
    FSubscription OrderedSubscription =
        Bus.Subscribe<&FChangedReceiver::Receive>( RelayNoneTopic, &OrderedReceiver, "Test", Runtime::EBusTopicNeed::Optional );

    SpawnedRef->Tell( FRoutedProbePayload{ .Value = 1U } );
    SpawnedRef->Tell( FRoutedProbePayload{ .Value = 2U } );
    SpawnedRef->Tell( FRoutedProbePayload{ .Value = 3U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    /**
     * INFO: One tick, three emissions of the same (actor, event): Latest coalesces to the
     *       final value only, None preserves every emission in drain order.
     */
    LUMEN_CHECK_EQ( LatestReceiver.Totals.size(), 1ULL );
    LUMEN_CHECK_EQ( LatestReceiver.Totals[0ULL], 3U );
    LUMEN_CHECK_EQ( OrderedReceiver.Totals.size(), 3ULL );
    LUMEN_CHECK_EQ( OrderedReceiver.Totals[0ULL], 1U );
    LUMEN_CHECK_EQ( OrderedReceiver.Totals[1ULL], 2U );
    LUMEN_CHECK_EQ( OrderedReceiver.Totals[2ULL], 3U );
}

LUMEN_TEST( FEngineModule_Relay, LateRelayReplaysCachedLatestEvent )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );
    TAtomic<UInt32> Count{ 0U };
    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &Count );
    LUMEN_CHECK_HAS_VALUE( SpawnedRef );

    FRouteProbeModule Probe( Bus );
    Probe.RegisterRelayLatest( *SpawnedRef );

    FChangedReceiver Receiver;
    FSubscription Subscription =
        Bus.Subscribe<&FChangedReceiver::Receive>( RelayLatestTopic, &Receiver, "Test", Runtime::EBusTopicNeed::Optional );

    SpawnedRef->Tell( FRoutedProbePayload{ .Value = 9U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_EQ( Receiver.Totals.size(), 1ULL );

    /**
     * INFO: Registering a second relay (different topic) after the emission replays the
     *       per-actor cached event synchronously at registration; subscribing afterwards
     *       receives it through the topic retention, proving the replay-time publish.
     */
    Probe.RegisterRelayLate( *SpawnedRef );

    FChangedReceiver LateReceiver;
    FSubscription LateSubscription =
        Bus.Subscribe<&FChangedReceiver::Receive>( RelayLateTopic, &LateReceiver, "Test", Runtime::EBusTopicNeed::Optional );

    LUMEN_CHECK_EQ( LateReceiver.Totals.size(), 1ULL );
    LUMEN_CHECK_EQ( LateReceiver.Totals[0ULL], 9U );
    LUMEN_CHECK_EQ( Receiver.Totals.size(), 1ULL );
}

LUMEN_TEST( FEngineModule_Relay, CacheOverflowEvictsButLiveActorKeepsRelaying )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner    = CreateWorld( Bus );
    const UInt64 WorldId = Runtime::Internal::FWorldServiceTestAccess::GetWorld( Owner )->GetWorldId();
    Bus.RegisterActorEventCache( WorldId, 64ULL );

    TAtomic<UInt32> Count{ 0U };
    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &Count );
    LUMEN_CHECK_HAS_VALUE( SpawnedRef );

    FRouteProbeModule Probe( Bus );
    Probe.RegisterRelayLatest( *SpawnedRef );

    SpawnedRef->Tell( FRoutedProbePayload{ .Value = 4U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    /**
     * INFO: Flood the bounded cache with forged distinct-slot events (several times its
     *       capacity): the CLOCK eviction must eventually drop the probe entry.
     */
    for ( UInt32 Round = 0U; Round < 3U; ++Round )
    {
        TVector<FMessage> Forged;
        for ( UInt32 Offset = 0U; Offset < 100U; ++Offset )
        {
            const UInt32 Slot = 1000U + Round * 100U + Offset;
            Forged.push_back(
                FMessage::MakeEvent<FProbeChangedEvent>( MakeActorId( Slot, 1U ), FProbeChangedEvent{ .Total = Slot } ) );
        }
        Bus.DispatchActorEvents( WorldId, TSpan<const FMessage>( Forged.data(), Forged.size() ) );
    }

    Probe.RegisterRelayLate( *SpawnedRef );

    FChangedReceiver LateReceiver;
    FSubscription LateSubscription =
        Bus.Subscribe<&FChangedReceiver::Receive>( RelayLateTopic, &LateReceiver, "Test", Runtime::EBusTopicNeed::Optional );

    LUMEN_CHECK_EQ( LateReceiver.Totals.size(), 0ULL );

    /**
     * INFO: Eviction is graceful, never durable: the live actor re-emitting re-inserts its
     *       cell and relaying resumes on the next dispatch. Subscribing first replays the
     *       topic-retained 4 from the pre-overflow dispatch, then 11 arrives live.
     */
    FChangedReceiver Receiver;
    FSubscription Subscription =
        Bus.Subscribe<&FChangedReceiver::Receive>( RelayLatestTopic, &Receiver, "Test", Runtime::EBusTopicNeed::Optional );
    SpawnedRef->Tell( FRoutedProbePayload{ .Value = 11U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    LUMEN_CHECK_EQ( Receiver.Totals.size(), 2ULL );
    LUMEN_CHECK_EQ( Receiver.Totals[0ULL], 4U );
    LUMEN_CHECK_EQ( Receiver.Totals[1ULL], 11U );
}

LUMEN_TEST( FEngineModule_Relay, SlotTurnoverDoesNotReplayDeadGeneration )
{
    /**
     * INFO: Pinned scenario: ONE world, sequential spawn A -> destroy -> spawn B, with no other
     *       world active and no interleaved allocation. The actor registry is process-global and
     *       allocates slots LIFO, so under exactly this pin B deterministically recycles A's slot
     *       with the next generation: and must not inherit A's cached projection.
     */
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );

    TAtomic<UInt32> CountA{ 0U };
    const auto RefA = Owner.Spawn<FTypedSpatialProbeActor>( {}, &CountA );
    LUMEN_CHECK_HAS_VALUE( RefA );

    FRouteProbeModule Probe( Bus );
    Probe.RegisterRelayLatest( *RefA );

    FChangedReceiver ReceiverA;
    FSubscription SubscriptionA =
        Bus.Subscribe<&FChangedReceiver::Receive>( RelayLatestTopic, &ReceiverA, "Test", Runtime::EBusTopicNeed::Optional );

    RefA->Tell( FRoutedProbePayload{ .Value = 10U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_EQ( ReceiverA.Totals.size(), 1ULL );
    LUMEN_CHECK_EQ( ReceiverA.Totals[0ULL], 10U );

    const FActorId IdA = RefA->GetId();
    LUMEN_CHECK_HAS_VALUE( Runtime::Internal::FWorldServiceTestAccess::GetWorld( Owner )->DestroyActor( IdA ) );

    TAtomic<UInt32> CountB{ 0U };
    const auto RefB = Owner.Spawn<FTypedSpatialProbeActor>( {}, &CountB );
    LUMEN_CHECK_HAS_VALUE( RefB );
    LUMEN_CHECK_EQ( ActorIdSlotIndex( RefB->GetId() ), ActorIdSlotIndex( IdA ) );
    LUMEN_CHECK_NOT_EQ( ActorIdGeneration( RefB->GetId() ), ActorIdGeneration( IdA ) );

    Probe.RegisterRelayLate( *RefB );

    FChangedReceiver ReceiverB;
    FSubscription SubscriptionB =
        Bus.Subscribe<&FChangedReceiver::Receive>( RelayLateTopic, &ReceiverB, "Test", Runtime::EBusTopicNeed::Optional );

    LUMEN_CHECK_EQ( ReceiverB.Totals.size(), 0ULL );

    RefB->Tell( FRoutedProbePayload{ .Value = 20U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    LUMEN_CHECK_EQ( ReceiverB.Totals.size(), 1ULL );
    LUMEN_CHECK_EQ( ReceiverB.Totals[0ULL], 20U );
    LUMEN_CHECK_EQ( ReceiverA.Totals.size(), 1ULL );
}

LUMEN_TEST( FEngineModule_Relay, StopsPublishingAfterModuleStop )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );
    TAtomic<UInt32> Count{ 0U };
    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &Count );
    LUMEN_CHECK_HAS_VALUE( SpawnedRef );

    FRouteProbeModule Probe( Bus );
    Probe.RegisterRelayLatest( *SpawnedRef );

    FChangedReceiver Receiver;
    FSubscription Subscription =
        Bus.Subscribe<&FChangedReceiver::Receive>( RelayLatestTopic, &Receiver, "Test", Runtime::EBusTopicNeed::Optional );

    SpawnedRef->Tell( FRoutedProbePayload{ .Value = 1U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_EQ( Receiver.Totals.size(), 1ULL );

    Probe.OnStop();

    SpawnedRef->Tell( FRoutedProbePayload{ .Value = 2U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    LUMEN_CHECK_EQ( Receiver.Totals.size(), 1ULL );
}

LUMEN_TEST( FEngineModule_Relay, DuplicateRegistrationPublishesOnce )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );
    TAtomic<UInt32> Count{ 0U };
    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &Count );
    LUMEN_CHECK_HAS_VALUE( SpawnedRef );

    FRouteProbeModule Probe( Bus );
    Probe.RegisterRelayLatest( *SpawnedRef );
    Probe.RegisterRelayLatest( *SpawnedRef );

    FChangedReceiver Receiver;
    FSubscription Subscription =
        Bus.Subscribe<&FChangedReceiver::Receive>( RelayLatestTopic, &Receiver, "Test", Runtime::EBusTopicNeed::Optional );

    SpawnedRef->Tell( FRoutedProbePayload{ .Value = 6U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    LUMEN_CHECK_EQ( Receiver.Totals.size(), 1ULL );
    LUMEN_CHECK_EQ( Receiver.Totals[0ULL], 6U );
}

LUMEN_TEST( FEngineModule_Relay, InvalidPayloadPublishesNothing )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );
    TAtomic<UInt32> Count{ 0U };
    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &Count );
    LUMEN_CHECK_HAS_VALUE( SpawnedRef );

    FRouteProbeModule Probe( Bus );
    Probe.AdvertiseRoute();
    Probe.RegisterRoute( *SpawnedRef );
    Probe.RegisterRelayLatest( *SpawnedRef );

    FChangedReceiver Receiver;
    FSubscription Subscription =
        Bus.Subscribe<&FChangedReceiver::Receive>( RelayLatestTopic, &Receiver, "Test", Runtime::EBusTopicNeed::Optional );

    /**
     * INFO: The sentinel payload is journaled by routing, refused at typed dispatch, and
     *       Handle never runs: so no event exists to relay.
     */
    Probe.SendRoute( FRoutedProbePayload{ .Value = 13U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    LUMEN_CHECK_EQ( Count.load( std::memory_order_relaxed ), 0U );
    LUMEN_CHECK_EQ( Receiver.Totals.size(), 0ULL );
}

LUMEN_TEST( FEngineModule_Relay, HandlerSendBackIsDeliveredAtNextTickNotCleared )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );
    TAtomic<UInt32> Count{ 0U };
    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &Count );
    LUMEN_CHECK_HAS_VALUE( SpawnedRef );

    FRouteProbeModule Probe( Bus );
    Probe.AdvertiseRoute();
    Probe.RegisterRoute( *SpawnedRef );
    Probe.RegisterRelayLatest( *SpawnedRef );

    FSendBackReceiver Receiver;
    Receiver.Probe = &Probe;
    FSubscription Subscription =
        Bus.Subscribe<&FSendBackReceiver::Receive>( RelayLatestTopic, &Receiver, "Test", Runtime::EBusTopicNeed::Optional );

    Probe.SendRoute( FRoutedProbePayload{ .Value = 1U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    /**
     * INFO: The relay handler sent value 7 back during the post-tick publication. It must be
     *       journaled for the NEXT tick: if dispatch ran before the journal clear, that clear
     *       would silently erase it here.
     */
    LUMEN_CHECK_EQ( Count.load( std::memory_order_relaxed ), 1U );
    LUMEN_CHECK_EQ( Receiver.Totals.size(), 1ULL );
    LUMEN_CHECK_TRUE( Receiver.bSentBack );

    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    LUMEN_CHECK_EQ( Count.load( std::memory_order_relaxed ), 2U );
    LUMEN_CHECK_EQ( Receiver.Totals.size(), 2ULL );
    LUMEN_CHECK_EQ( Receiver.Totals[1ULL], 7U );
}

LUMEN_TEST( FEngineModule_Relay, WorldCreationDuringDispatchKeepsTickLoopAlive )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );
    TAtomic<UInt32> Count{ 0U };
    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &Count );
    LUMEN_CHECK_HAS_VALUE( SpawnedRef );

    FRouteProbeModule Probe( Bus );
    Probe.RegisterRelayLatest( *SpawnedRef );

    FWorldCreatingReceiver Receiver;
    Receiver.Bus = &Bus;
    FSubscription Subscription =
        Bus.Subscribe<&FWorldCreatingReceiver::Receive>( RelayLatestTopic, &Receiver, "Test", Runtime::EBusTopicNeed::Optional );

    /**
     * INFO: Safety regression: the handler creates a second world during post-tick relay
     *       publication, growing the provider's Worlds vector (1 -> 2, reallocation) while
     *       OnTickUpdate is mid-iteration. The tick loop must survive on its retained lease
     *       copy and finish the frame cleanly.
     */
    SpawnedRef->Tell( FRoutedProbePayload{ .Value = 3U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    LUMEN_CHECK_TRUE( Receiver.bCreated );
    LUMEN_CHECK_TRUE( Receiver.SecondWorld.IsValid() );
    LUMEN_CHECK_EQ( Receiver.Totals.size(), 1ULL );
    LUMEN_CHECK_EQ( Receiver.Totals[0ULL], 3U );
    LUMEN_CHECK_EQ( Owner.GetLastCompletedFrame(), 1ULL );

    /**
     * INFO: The loop re-reads Worlds.size() each iteration, so the world created mid-dispatch
     *       is ticked in this same Frame.Update (frame 1), then again on the next (frame 2).
     */
    LUMEN_CHECK_EQ( Receiver.SecondWorld.GetLastCompletedFrame(), 1ULL );

    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
    LUMEN_CHECK_EQ( Receiver.SecondWorld.GetLastCompletedFrame(), 2ULL );
}

LUMEN_TEST( FEngineModule_Relay, DetachDuringReplayLeavesNoZombieRelay )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );
    TAtomic<UInt32> Count{ 0U };
    const auto SpawnedRef = Owner.Spawn<FTypedSpatialProbeActor>( {}, &Count );
    LUMEN_CHECK_HAS_VALUE( SpawnedRef );

    /**
     * INFO: Prime the per-actor Latest cache through a first relay, then register a second
     *       relay whose own handler stops its module during the synchronous replay.
     */
    FRouteProbeModule Probe( Bus );
    Probe.RegisterRelayLatest( *SpawnedRef );
    SpawnedRef->Tell( FRoutedProbePayload{ .Value = 1U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    FStoppingRelayModule Stopping( Bus );
    Stopping.RegisterRelayAndSubscribe( *SpawnedRef );
    LUMEN_CHECK_EQ( Stopping.ReceivedCount, 1U );

    /**
     * INFO: A zombie relay would publish the next emission to the Late topic (retained would
     *       become 2); a correctly tombstoned+compacted entry leaves the retained value at 1.
     */
    SpawnedRef->Tell( FRoutedProbePayload{ .Value = 2U } );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    FChangedReceiver Receiver;
    FSubscription Subscription =
        Bus.Subscribe<&FChangedReceiver::Receive>( RelayLateTopic, &Receiver, "Test", Runtime::EBusTopicNeed::Optional );

    LUMEN_CHECK_EQ( Receiver.Totals.size(), 1ULL );
    LUMEN_CHECK_EQ( Receiver.Totals[0ULL], 1U );
}

LUMEN_TEST( FWorldService_SpawnDesc, ValidationRunsBeforeAnyMutation )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    /**
     * INFO: MaxActors is one, so any rejection that mutated the world would consume the only slot.
     */
    FWorldOwner Owner = CreateWorld( Bus );
    TVector<UInt32> Order;
    TAtomic<UInt32> Count{ 0U };

    const auto BadMeshSpawn =
        Owner.Spawn<FIngressProbeActor>( FSpawnDesc{ .Mesh = TOptional<FMeshAttachment>{ FMeshAttachment{} } }, &Order, 1U );
    LUMEN_CHECK_TRUE( not BadMeshSpawn and BadMeshSpawn.Error() == EActorSpawnError::InvalidSpawnDesc );

    const auto BadTransformSpawn = Owner.Spawn<FIngressProbeActor>(
        FSpawnDesc{ .Transform = Maths::FMat4x4f::Translate( Maths::FVec3f{ 1.0F } ) }, &Order, 1U );
    LUMEN_CHECK_TRUE( not BadTransformSpawn and BadTransformSpawn.Error() == EActorSpawnError::InvalidSpawnDesc );

    const auto BadGeometrySpawn =
        Owner.Spawn<FTypedSpatialProbeActor>( FSpawnDesc{ .Mesh = TOptional<FMeshAttachment>{ FMeshAttachment{} } }, &Count );
    LUMEN_CHECK_TRUE( not BadGeometrySpawn and BadGeometrySpawn.Error() == EActorSpawnError::InvalidSpawnDesc );

    Maths::FMat4x4f NonFiniteTransform = Maths::FMat4x4f::Identity();
    NonFiniteTransform[0].Data[0]      = std::numeric_limits<Float32>::quiet_NaN();
    const auto BadFiniteSpawn = Owner.Spawn<FTypedSpatialProbeActor>( FSpawnDesc{ .Transform = NonFiniteTransform }, &Count );
    LUMEN_CHECK_TRUE( not BadFiniteSpawn and BadFiniteSpawn.Error() == EActorSpawnError::InvalidSpawnDesc );

    LUMEN_CHECK_EQ( Runtime::Internal::FWorldServiceTestAccess::GetWorld( Owner )->GetAttachedMeshCount(), 0ULL );
    LUMEN_CHECK_HAS_VALUE( Owner.Spawn<FIngressProbeActor>( FSpawnDesc{}, &Order, 1U ) );
}

LUMEN_TEST( FWorldService_SpawnDesc, InitialTransformAppliesToSpatialActor )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );
    TAtomic<UInt32> Count{ 0U };

    const Maths::FMat4x4f Initial = Maths::FMat4x4f::Translate( Maths::FVec3f{ 2.0F, 0.0F, 0.0F } );
    const auto SpawnedRef         = Owner.Spawn<FTypedSpatialProbeActor>( FSpawnDesc{ .Transform = Initial }, &Count );
    LUMEN_CHECK_HAS_VALUE( SpawnedRef );

    const FSpatialCommittedView Committed =
        Runtime::Internal::FWorldServiceTestAccess::GetWorld( Owner )->GetSpatialRegistry().GetCommittedView();
    LUMEN_CHECK_EQ( Committed.EntityIDs.size(), 1ULL );
    LUMEN_CHECK_EQ( Committed.EntityIDs[0ULL], SpawnedRef->GetId() );
    LUMEN_CHECK_TRUE( Committed.Transforms[0ULL] == Initial );
}

LUMEN_TEST( FWorldService_Guest, SpawnsInASharedWorldUntilItLeaves )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner Owner = CreateWorld( Bus, 4U );
    LUMEN_CHECK_HAS_VALUE( Ask( Bus, "Game", Topics::World::Share, FWorldShare{ .Name = "Main", .World = Owner } ) );

    TAtomic<UInt32> Count{ 0U };
    const auto Native = Owner.Spawn<FTypedSpatialProbeActor>( {}, &Count );
    LUMEN_CHECK_HAS_VALUE( Native );

    const auto Found = Ask( Bus, "Mod.A", Topics::World::Find, FWorldQuery{ .Name = "main" } );
    LUMEN_CHECK_HAS_VALUE( Found );
    LUMEN_CHECK_EQ( Found->GetWorldId(), Owner.GetWorldId() );
    const auto Kept      = Found->Spawn<FTypedSpatialProbeActor>( {}, &Count );
    const auto Destroyed = Found->Spawn<FTypedSpatialProbeActor>( {}, &Count );
    LUMEN_CHECK_HAS_VALUE( Kept );
    LUMEN_CHECK_HAS_VALUE( Destroyed );
    LUMEN_CHECK_HAS_VALUE( Found->DestroyActor( Destroyed->GetId() ) );

    /** NOTE: Another module leaving takes nothing away from this guest. */
    const FWorld *const World = Runtime::Internal::FWorldServiceTestAccess::GetWorld( Owner );
    LUMEN_CHECK_TRUE( Bus.Send( Topics::World::UnregisterOwner, FServiceOwnerRelease{ .Owner = "Mod.B" } ) );
    LUMEN_CHECK_TRUE( World->HasActor( Kept->GetId() ) );

    LUMEN_CHECK_TRUE( Bus.Send( Topics::World::UnregisterOwner, FServiceOwnerRelease{ .Owner = "Mod.A" } ) );
    LUMEN_CHECK_FALSE( World->HasActor( Kept->GetId() ) );
    LUMEN_CHECK_TRUE( World->HasActor( Native->GetId() ) );
    LUMEN_CHECK_TRUE( Owner.IsValid() );
}

LUMEN_TEST( FWorldService_Share, ANameBelongsToOneOpenWorld )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FWorldOwner First        = CreateWorld( Bus );
    const FWorldOwner Second = CreateWorld( Bus );
    const auto Share         = [&Bus] ( const FStringView InCaller, const FString &InName, const FWorldOwner &InWorld )
    {
        return Ask( Bus, InCaller, Topics::World::Share, FWorldShare{ .Name = InName, .World = InWorld } );
    };

    const auto Missing = Ask( Bus, "Mod.A", Topics::World::Find, FWorldQuery{ .Name = "Main" } );
    LUMEN_CHECK_HAS_ERROR( Missing );
    LUMEN_CHECK_TRUE( Missing.Error().Message.find( "none" ) != FString::npos );

    LUMEN_CHECK_HAS_ERROR( Share( "", "Main", First ) );
    LUMEN_CHECK_HAS_ERROR( Share( "Game", "", First ) );
    LUMEN_CHECK_HAS_ERROR( Share( "Game", "Main", FWorldOwner{} ) );
    LUMEN_CHECK_HAS_VALUE( Share( "Game", "Main", First ) );
    LUMEN_CHECK_HAS_VALUE( Share( "Game", "Main", First ) );
    LUMEN_CHECK_HAS_ERROR( Share( "Mod.A", "Mine", First ) );

    const auto Taken = Share( "Other", "MAIN", Second );
    LUMEN_CHECK_HAS_ERROR( Taken );
    LUMEN_CHECK_TRUE( Taken.Error().Message.find( "Game" ) != FString::npos );

    /** NOTE: A closed world leaves its name; so does a module that stops. */
    First.Reset();
    LUMEN_CHECK_HAS_ERROR( Ask( Bus, "Mod.A", Topics::World::Find, FWorldQuery{ .Name = "Main" } ) );
    LUMEN_CHECK_HAS_VALUE( Share( "Other", "Main", Second ) );
    LUMEN_CHECK_TRUE( Bus.Send( Topics::World::UnregisterOwner, FServiceOwnerRelease{ .Owner = "Other" } ) );
    LUMEN_CHECK_HAS_ERROR( Ask( Bus, "Mod.A", Topics::World::Find, FWorldQuery{ .Name = "Main" } ) );
}

LUMEN_TEST( FWorldService_Statistics, AddsUpTheOpenWorldsOnly )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );
    const auto GetStatistics = [&Bus] ()
    {
        return Ask( Bus, "Test", Topics::World::GetStatistics, FWorldStatisticsQuery{} );
    };
    LUMEN_CHECK_EQ( GetStatistics().WorldCount, 0ULL );

    FWorldOwner First = CreateWorld( Bus, 4U );
    FWorldOwner Other = CreateWorld( Bus, 4U );

    TVector<UInt32> Order;
    TAtomic<UInt32> Count{ 0U };
    FWorld *const FirstWorld = Runtime::Internal::FWorldServiceTestAccess::GetWorld( First );
    LUMEN_CHECK_HAS_VALUE( FirstWorld->SpawnActor<FIngressProbeActor>( &Order, 1U ) );
    const auto Spatial = First.Spawn<FTypedSpatialProbeActor>( {}, &Count );
    LUMEN_CHECK_HAS_VALUE( Spatial );
    LUMEN_CHECK_HAS_VALUE( FirstWorld->AttachMesh( Spatial->GetId(), FRenderGeometryId{ 1ULL }, {} ) );
    LUMEN_CHECK_HAS_VALUE( Other.Spawn<FTypedSpatialProbeActor>( {}, &Count ) );

    const FWorldStatistics Both = GetStatistics();
    LUMEN_CHECK_EQ( Both.WorldCount, 2ULL );
    LUMEN_CHECK_EQ( Both.ActorCount, 3ULL );
    LUMEN_CHECK_EQ( Both.EntityCount, 2ULL );
    LUMEN_CHECK_EQ( Both.MeshCount, 1ULL );

    /** NOTE: Closed is enough: the provider drops the storage only at its next tick. */
    First.Reset();
    const FWorldStatistics Remaining = GetStatistics();
    LUMEN_CHECK_EQ( Remaining.WorldCount, 1ULL );
    LUMEN_CHECK_EQ( Remaining.ActorCount, 1ULL );
    LUMEN_CHECK_EQ( Remaining.EntityCount, 1ULL );
    LUMEN_CHECK_EQ( Remaining.MeshCount, 0ULL );
}

LUMEN_TEST( FWorldService_TickFailure, DefaultPolicyPublishesTickFailedAndRequestsExit )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FTickFailureRecorder Recorder;
    Bus.Advertise( Topics::Engine::ExitRequested, "Test" );
    Bus.Advertise( Topics::World::TickFailed, "Test" );
    FSubscription ExitSubscription =
        Bus.Subscribe<&FTickFailureRecorder::OnExit>( Topics::Engine::ExitRequested, &Recorder, "Test" );
    FSubscription TickSubscription =
        Bus.Subscribe<&FTickFailureRecorder::OnTickFailed>( Topics::World::TickFailed, &Recorder, "Test" );

    FWorldOwner Owner = CreateWorld( Bus );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{ .DeltaSeconds = std::numeric_limits<Float64>::quiet_NaN() } );

    LUMEN_CHECK_EQ( Recorder.TickFailedErrors.size(), 1ULL );
    LUMEN_CHECK_EQ( Recorder.TickFailedErrors[0ULL], EWorldTickError::InvalidDeltaTime );
    LUMEN_CHECK_EQ( Recorder.ExitCount, 1U );
    static_cast<void>( Owner );
}

LUMEN_TEST( FWorldService_TickFailure, ContinuePolicyKeepsTickingWithoutExitRequest )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );

    FTickFailureRecorder Recorder;
    Bus.Advertise( Topics::Engine::ExitRequested, "Test" );
    Bus.Advertise( Topics::World::TickFailed, "Test" );
    FSubscription ExitSubscription =
        Bus.Subscribe<&FTickFailureRecorder::OnExit>( Topics::Engine::ExitRequested, &Recorder, "Test" );
    FSubscription TickSubscription =
        Bus.Subscribe<&FTickFailureRecorder::OnTickFailed>( Topics::World::TickFailed, &Recorder, "Test" );

    FWorldDesc Desc;
    Desc.MaxActors         = 1ULL;
    Desc.TickFailurePolicy = ETickFailurePolicy::Continue;
    auto Created           = Bus.Request( Topics::World::Create, Desc );
    LUMEN_CHECK_HAS_VALUE( Created );
    LUMEN_CHECK_HAS_VALUE( *Created );
    FWorldOwner Owner = std::move( **Created );

    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{ .DeltaSeconds = std::numeric_limits<Float64>::quiet_NaN() } );
    LUMEN_CHECK_EQ( Recorder.TickFailedErrors.size(), 1ULL );
    LUMEN_CHECK_EQ( Recorder.ExitCount, 0U );

    /**
     * INFO: The world itself is unharmed by the refused tick: the next valid frame completes.
     */
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{ .DeltaSeconds = 0.016 } );
    LUMEN_CHECK_EQ( Owner.GetLastCompletedFrame(), 1ULL );
}

LUMEN_TEST( FWorldService_Create, RejectsDescriptorBeyondTheReserveBound )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineWorldModule Module( Bus );
    LUMEN_CHECK_HAS_VALUE( Module.OnStart() );

    FWorldDesc Desc;
    Desc.MaxActors = MaxWorldCapacity + 1ULL;
    auto Created   = Bus.Request( Topics::World::Create, Desc );
    LUMEN_CHECK_HAS_VALUE( Created );
    LUMEN_CHECK_HAS_ERROR( *Created );
    LUMEN_CHECK_EQ( ( *Created ).Error().Code, Runtime::ERuntimeErrorCode::InvalidDesc );
}

} // namespace Lumen

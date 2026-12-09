/**
 * @file WorldServiceTests.cpp
 * @brief Functional tests for World service scheduling, shared leases and deferred destruction.
 */

#include <Actor/Actor.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>
#include <Tests/UnitTest.hpp>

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

        FIngressProbeActor ( const ActorID InId, TVector<UInt32> *const InOrder, const UInt32 InMarker ) noexcept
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

        FWorldStorageProbeActor ( const ActorID InId, Bool *const InDestroyed ) noexcept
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

    [[nodiscard]] FWorldDesc MakeWorldDesc () noexcept
    {
        return FWorldDesc{ .MaxActors = 1ULL };
    }

    [[nodiscard]] FWorldOwner CreateWorld ( Runtime::FEngineBus &InBus )
    {
        auto Created = InBus.Request( Topics::World::Create, MakeWorldDesc() );
        LUMEN_CHECK_HAS_VALUE( Created );
        LUMEN_CHECK_HAS_VALUE( *Created );
        return std::move( **Created );
    }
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
    auto FirstActor  = First.Get()->TrySpawnActor<FIngressProbeActor>( &Order, 1U );
    auto SecondActor = Second.Get()->TrySpawnActor<FIngressProbeActor>( &Order, 2U );
    LUMEN_CHECK_HAS_VALUE( FirstActor );
    LUMEN_CHECK_HAS_VALUE( SecondActor );

    const FMessage Message = FMessage::Make( 1U, InvalidActorID, 0U );
    LUMEN_CHECK_HAS_VALUE( Second.Post( ( *SecondActor )->GetId(), Message ) );
    LUMEN_CHECK_HAS_VALUE( First.Post( ( *FirstActor )->GetId(), Message ) );
    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    LUMEN_CHECK_EQ( Order.size(), 2ULL );
    LUMEN_CHECK_EQ( Order[0], 1U );
    LUMEN_CHECK_EQ( Order[1], 2U );
    LUMEN_CHECK_EQ( First.GetLastCompletedFrame(), 1ULL );
    LUMEN_CHECK_EQ( Second.GetLastCompletedFrame(), 1ULL );
    LUMEN_CHECK_EQ( First.GetJournal()->GetRecordCount(), 0ULL );
    LUMEN_CHECK_EQ( Second.GetJournal()->GetRecordCount(), 0ULL );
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
    LUMEN_CHECK_TRUE( First.Get() == Second.Get() );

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
    LUMEN_CHECK_TRUE( First.Get() == nullptr );
    LUMEN_CHECK_TRUE( Second.GetJournal() == nullptr );
    LUMEN_CHECK_EQ( First.GetLastCompletedFrame(), 1ULL );
    LUMEN_CHECK_EQ( Second.GetLastCompletedFrame(), 1ULL );

    const auto Posted = First.Post( InvalidActorID, FMessage::Make( 1U, InvalidActorID, 0U ) );
    LUMEN_CHECK_HAS_ERROR( Posted );
    LUMEN_CHECK_EQ( Posted.Error(), EWorldPostError::WorldClosed );

    FWorldHandle Empty;
    const auto EmptyPosted = Empty.Post( InvalidActorID, FMessage::Make( 1U, InvalidActorID, 0U ) );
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
        auto Actor = Owner.Get()->TrySpawnActor<FWorldStorageProbeActor>( &bDestroyed );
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
    LUMEN_CHECK_TRUE( World.Get() == nullptr );
    const auto Posted = World.Post( InvalidActorID, FMessage::Make( 1U, InvalidActorID, 0U ) );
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

    const auto Posted = External.Post( InvalidActorID, FMessage::Make( 1U, InvalidActorID, 0U ) );
    LUMEN_CHECK_HAS_ERROR( Posted );
    LUMEN_CHECK_EQ( Posted.Error(), EWorldPostError::WorldClosed );
    External.Reset();
}

} // namespace Lumen

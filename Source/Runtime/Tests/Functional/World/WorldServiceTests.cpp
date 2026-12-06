/**
 * @file WorldServiceTests.cpp
 * @brief Functional tests for World service scheduling and handle lifetime.
 */

#include <Actor/Actor.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>
#include <Tests/UnitTest.hpp>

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

    [[nodiscard]] FWorldDesc MakeWorldDesc () noexcept
    {
        return FWorldDesc{ .MaxActors = 1ULL };
    }

    [[nodiscard]] FWorldHandle CreateWorld ( Runtime::FEngineBus &InBus )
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

    FWorldHandle First  = CreateWorld( Bus );
    FWorldHandle Second = CreateWorld( Bus );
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

LUMEN_TEST( FWorldHandle_Reset, ProviderStopInvalidatesExternalHandle )
{
    Runtime::FEngineBus Bus;
    TUniquePtr<Runtime::FEngineWorldModule> Module = MakeUnique<Runtime::FEngineWorldModule>( Bus );
    LUMEN_CHECK_HAS_VALUE( Module->OnStart() );
    FWorldHandle World = CreateWorld( Bus );

    Module->OnStop();
    LUMEN_CHECK_FALSE( World.IsValid() );
    LUMEN_CHECK_TRUE( World.Get() == nullptr );
    const auto Posted = World.Post( InvalidActorID, FMessage::Make( 1U, InvalidActorID, 0U ) );
    LUMEN_CHECK_HAS_ERROR( Posted );
    LUMEN_CHECK_EQ( Posted.Error(), EWorldPostError::InvalidHandle );
}

} // namespace Lumen

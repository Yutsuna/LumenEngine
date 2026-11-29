/**
 * @file WorldServiceTests.cpp
 * @brief Centralized world scheduling and handle lifetime tests.
 */

#include <Actor/Actor.hpp>
#include <Engine/Modules/LaunchWorldModule.hpp>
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
} // namespace

LUMEN_TEST( FWorldService_Tick, AppliesIngressInStableOrderWithoutFixedStep )
{
    Launch::FLaunchWorldModule Module;
    auto First  = Module.CreateWorld( MakeWorldDesc() );
    auto Second = Module.CreateWorld( MakeWorldDesc() );
    LUMEN_CHECK_HAS_VALUE( First );
    LUMEN_CHECK_HAS_VALUE( Second );

    TVector<UInt32> Order;
    auto FirstActor  = First->Get()->TrySpawnActor<FIngressProbeActor>( &Order, 1U );
    auto SecondActor = Second->Get()->TrySpawnActor<FIngressProbeActor>( &Order, 2U );
    LUMEN_CHECK_HAS_VALUE( FirstActor );
    LUMEN_CHECK_HAS_VALUE( SecondActor );

    const FMessage Message = FMessage::Make( 1U, InvalidActorID, 0U );
    LUMEN_CHECK_HAS_VALUE( Second->Post( ( *SecondActor )->GetId(), Message ) );
    LUMEN_CHECK_HAS_VALUE( First->Post( ( *FirstActor )->GetId(), Message ) );
    Module.Tick( 0.0, 0.0 );

    LUMEN_CHECK_EQ( Order.size(), 2ULL );
    LUMEN_CHECK_EQ( Order[0], 1U );
    LUMEN_CHECK_EQ( Order[1], 2U );
    LUMEN_CHECK_EQ( First->GetLastCompletedFrame(), 1ULL );
    LUMEN_CHECK_EQ( Second->GetLastCompletedFrame(), 1ULL );
    LUMEN_CHECK_EQ( First->GetJournal()->GetRecordCount(), 0ULL );
    LUMEN_CHECK_EQ( Second->GetJournal()->GetRecordCount(), 0ULL );

    Module.Tick( 0.0, 0.0 );
    LUMEN_CHECK_EQ( Order.size(), 2ULL );
}

LUMEN_TEST( FWorldHandle_Reset, ProviderDestructionInvalidatesExternalHandle )
{
    TUniquePtr<Launch::FLaunchWorldModule> Module = MakeUnique<Launch::FLaunchWorldModule>();
    auto World                                    = Module->CreateWorld( MakeWorldDesc() );
    LUMEN_CHECK_HAS_VALUE( World );
    Module.Reset();

    LUMEN_CHECK_FALSE( World->IsValid() );
    LUMEN_CHECK_TRUE( World->Get() == nullptr );
    const auto Posted = World->Post( InvalidActorID, FMessage::Make( 1U, InvalidActorID, 0U ) );
    LUMEN_CHECK_HAS_ERROR( Posted );
    LUMEN_CHECK_EQ( Posted.Error(), Launch::EWorldPostError::InvalidHandle );
    World->Reset();
}

} // namespace Lumen

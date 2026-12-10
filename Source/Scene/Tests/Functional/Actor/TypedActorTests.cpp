/**
 * @file TypedActorTests.cpp
 * @brief Contracts for the CRTP typed actor dispatch, event emission and world tick validation.
 */

#include <Actor/TypedActor.hpp>
#include <Tests/UnitTest.hpp>
#include <World/World.hpp>

#include <AllocationTracking.hpp>

#include <limits>

namespace Lumen
{

namespace
{

    struct FAddPayload final
    {
        LUMEN_ACTOR_MESSAGE( "Tests.Typed.Add", 1 )

        Int32 Value = 0;

        [[nodiscard]] constexpr Bool IsValid () const noexcept
        {
            return Value >= 0;
        }
    };

    struct FResetPayload final
    {
        LUMEN_ACTOR_MESSAGE( "Tests.Typed.Reset", 1 )
    };

    struct FChangedEvent final
    {
        LUMEN_ACTOR_EVENT( "Tests.Typed.Changed" )

        Int32 Total = 0;
    };

    struct FTypedProbeState final
    {
        Int32 Total       = 0;
        UInt32 AddCalls   = 0;
        UInt32 SpawnCalls = 0;
        UInt32 FixedCalls = 0;
        Float32 LastDelta = 0.0F;
        Bool bTicked      = false;
        Bool bFixedPhase  = false;
    };

    class FTypedProbeActor final : public TActor<FTypedProbeActor>
    {
    public:

        using Messages = TMessageList<FAddPayload, FResetPayload>;
        using Events   = TEventList<FChangedEvent>;

        using TActor::TActor;

        using TActor::OnFixedTick;
        using TActor::OnTick;

        FTypedProbeActor ( const FActorId InId, FTypedProbeState *InState ) noexcept : TActor( InId ), State( InState )
        {
        }

        void OnSpawn () noexcept
        {
            ++State->SpawnCalls;
            Emit( FChangedEvent{ .Total = State->Total } );
        }

        void OnTick ( const Float32 InDelta ) noexcept
        {
            State->LastDelta = InDelta;
            State->bTicked   = true;
        }

        [[nodiscard]] EActorTickPhase GetTickPhase () const noexcept override
        {
            return State->bFixedPhase ? EActorTickPhase::FixedUpdate : EActorTickPhase::Update;
        }

        void OnFixedTick ( const Float32 ) noexcept
        {
            ++State->FixedCalls;
            Emit( FChangedEvent{ .Total = 100 + static_cast<Int32>( State->FixedCalls ) } );
        }

        void Handle ( const FAddPayload &InPayload ) noexcept
        {
            ++State->AddCalls;
            State->Total += InPayload.Value;
            Emit( FChangedEvent{ .Total = State->Total } );
        }

        void Handle ( const FResetPayload & ) noexcept
        {
            State->Total = 0;
        }

    private:

        FTypedProbeState *State = nullptr;
    };

    static_assert( Concepts::CMessageListed<FTypedProbeActor, FAddPayload> );
    static_assert( Concepts::CEventListed<FTypedProbeActor, FChangedEvent> );

    [[nodiscard]] FWorldDesc MakeTypedWorldDesc () noexcept
    {
        FWorldDesc Desc;
        Desc.WorkerCount = 1U;
        Desc.MaxActors   = 4ULL;

        return Desc;
    }

} // namespace

LUMEN_TEST( TActor_Dispatch, RoutesValidMessagesAndBridgesHooks )
{
    FTypedProbeState State;

    FWorld World( MakeTypedWorldDesc() );
    const auto Spawned = World.SpawnActor<FTypedProbeActor>( &State );

    LUMEN_CHECK_HAS_VALUE( Spawned );
    LUMEN_CHECK_EQ( State.SpawnCalls, 1U );

    LUMEN_CHECK_TRUE( ( *Spawned )->EnqueueMessage( FMessage::Make<FAddPayload>( InvalidActorId, FAddPayload{ .Value = 7 } ) ) );
    LUMEN_CHECK_HAS_VALUE( World.Tick( 0.016 ) );

    LUMEN_CHECK_EQ( State.AddCalls, 1U );
    LUMEN_CHECK_EQ( State.Total, 7 );
    LUMEN_CHECK_TRUE( State.bTicked );
    LUMEN_CHECK_EQ( State.LastDelta, static_cast<Float32>( 0.016 ) );
}

LUMEN_TEST( TActor_Dispatch, RejectsInvalidAndForgedPayloadsBeforeHandle )
{
    FTypedProbeState State;

    FWorld World( MakeTypedWorldDesc() );
    const auto Spawned = World.SpawnActor<FTypedProbeActor>( &State );

    LUMEN_CHECK_HAS_VALUE( Spawned );

    /**
     * INFO: A payload refused by IsValid (negative value standing in for NaN/out-of-range) never reaches Handle.
     */
    LUMEN_CHECK_TRUE( ( *Spawned )->EnqueueMessage( FMessage::Make<FAddPayload>( InvalidActorId, FAddPayload{ .Value = -5 } ) ) );

    /**
     * INFO: A forged header with the right identity but the wrong recorded size is rejected by GetPayload.
     */
    FMessage Forged;
    Forged.Type        = FAddPayload::MessageSchema.Id;
    Forged.Sender      = InvalidActorId;
    Forged.PayloadSize = 3U;
    LUMEN_CHECK_TRUE( ( *Spawned )->EnqueueMessage( Forged ) );

    LUMEN_CHECK_HAS_VALUE( World.Tick( 0.016 ) );
    LUMEN_CHECK_EQ( State.AddCalls, 0U );
    LUMEN_CHECK_EQ( State.Total, 0 );
}

LUMEN_TEST( TActor_Dispatch, UnknownMessageIsLoggedOncePerType )
{
    FTypedProbeState State;

    FWorld World( MakeTypedWorldDesc() );
    const auto Spawned = World.SpawnActor<FTypedProbeActor>( &State );

    LUMEN_CHECK_HAS_VALUE( Spawned );

    const UInt64 LogsBefore = Internal::GetUnknownMessageLogCount();
    const FMessage UnknownMessage{ FMessage::Make( FHash::StringHash( "Tests.Typed.Unknown" ), InvalidActorId ) };

    LUMEN_CHECK_TRUE( ( *Spawned )->EnqueueMessage( UnknownMessage ) );
    LUMEN_CHECK_TRUE( ( *Spawned )->EnqueueMessage( UnknownMessage ) );
    LUMEN_CHECK_HAS_VALUE( World.Tick( 0.016 ) );

    LUMEN_CHECK_EQ( Internal::GetUnknownMessageLogCount(), LogsBefore + 1ULL );
    LUMEN_CHECK_EQ( State.AddCalls, 0U );
}

LUMEN_TEST( TActor_Emit, InitialAndChangeEventsDrainAtTheFence )
{
    FTypedProbeState State;

    FWorld World( MakeTypedWorldDesc() );
    const auto Spawned = World.SpawnActor<FTypedProbeActor>( &State );

    LUMEN_CHECK_HAS_VALUE( Spawned );

    /**
     * INFO: OnSpawn emitted before any tick: the world drain only happens at a phase fence.
     */
    LUMEN_CHECK_EQ( World.GetPendingEvents().size(), 0ULL );

    LUMEN_CHECK_HAS_VALUE( World.Tick( 0.016 ) );
    LUMEN_CHECK_EQ( World.GetPendingEvents().size(), 1ULL );
    LUMEN_CHECK_EQ( World.GetPendingEvents()[0ULL].Type, FChangedEvent::EventName.Id );
    LUMEN_CHECK_EQ( World.GetPendingEvents()[0ULL].GetPayloadUnchecked<FChangedEvent>().Total, 0 );

    LUMEN_CHECK_TRUE( ( *Spawned )->EnqueueMessage( FMessage::Make<FAddPayload>( InvalidActorId, FAddPayload{ .Value = 3 } ) ) );
    LUMEN_CHECK_HAS_VALUE( World.Tick( 0.016 ) );

    LUMEN_CHECK_EQ( World.GetPendingEvents().size(), 1ULL );
    LUMEN_CHECK_EQ( World.GetPendingEvents()[0ULL].GetPayloadUnchecked<FChangedEvent>().Total, 3 );
}

LUMEN_TEST( TActor_Emit, FixedStepEventsAccumulateAcrossMergesWithinTheTick )
{
    FTypedProbeState State;
    State.bFixedPhase = true;

    FWorldDesc Desc     = MakeTypedWorldDesc();
    Desc.FixedDeltaTime = 0.01;
    FWorld World( Desc );

    const auto Spawned = World.SpawnActor<FTypedProbeActor>( &State );

    LUMEN_CHECK_HAS_VALUE( Spawned );

    /**
     * INFO: Three fixed steps merge at three fences (plus the empty variable merge): OnSpawn's event and the
     *       step events must all survive until the tick ends instead of being cleared by a later merge.
     */
    LUMEN_CHECK_HAS_VALUE( World.Tick( 0.035 ) );
    LUMEN_CHECK_EQ( State.FixedCalls, 3U );
    LUMEN_CHECK_EQ( World.GetPendingEvents().size(), 4ULL );
    LUMEN_CHECK_EQ( World.GetPendingEvents()[0ULL].GetPayloadUnchecked<FChangedEvent>().Total, 0 );
    LUMEN_CHECK_EQ( World.GetPendingEvents()[1ULL].GetPayloadUnchecked<FChangedEvent>().Total, 101 );
    LUMEN_CHECK_EQ( World.GetPendingEvents()[2ULL].GetPayloadUnchecked<FChangedEvent>().Total, 102 );
    LUMEN_CHECK_EQ( World.GetPendingEvents()[3ULL].GetPayloadUnchecked<FChangedEvent>().Total, 103 );

    /**
     * INFO: The next tick clears the accumulation at entry; below one fixed step nothing new drains.
     */
    LUMEN_CHECK_HAS_VALUE( World.Tick( 0.001 ) );
    LUMEN_CHECK_EQ( World.GetPendingEvents().size(), 0ULL );
}

LUMEN_TEST( FActorEmitContext, ReservedEventsAndMessagesDoNotAllocate )
{
    FActorEmitContext Context;
    constexpr USize EmissionCount = 1000ULL;
    Context.Reserve( EmissionCount );

    const FMessage Command = FMessage::Make<FAddPayload>( 9ULL, FAddPayload{ .Value = 1 } );
    const FMessage Event   = FMessage::MakeEvent<FChangedEvent>( 1ULL, FChangedEvent{} );

    UInt64 AllocationCount = 0ULL;
    {
        const FAllocationTrackingScope Tracking;
        for ( USize Index = 0ULL; Index < EmissionCount; ++Index )
        {
            LUMEN_CHECK_HAS_VALUE( Context.Emit( 1ULL, Command ) );
            LUMEN_CHECK_HAS_VALUE( Context.EmitEvent( Event ) );
        }
        AllocationCount = Tracking.GetCount();
    }

    LUMEN_CHECK_EQ( AllocationCount, 0ULL );
    LUMEN_CHECK_EQ( Context.GetEmissions().size(), EmissionCount );
    LUMEN_CHECK_EQ( Context.GetPendingEvents().size(), EmissionCount );
}

LUMEN_TEST( FWorld_TickValidation, RejectsNonFiniteAndUnrepresentableDeltas )
{
    FWorld World( MakeTypedWorldDesc() );

    const auto NaNResult = World.Tick( std::numeric_limits<Float64>::quiet_NaN() );

    LUMEN_CHECK_HAS_ERROR( NaNResult );
    LUMEN_CHECK_EQ( NaNResult.Error(), EWorldTickError::InvalidDeltaTime );

    const auto InfiniteResult = World.Tick( std::numeric_limits<Float64>::infinity() );

    LUMEN_CHECK_HAS_ERROR( InfiniteResult );
    LUMEN_CHECK_EQ( InfiniteResult.Error(), EWorldTickError::InvalidDeltaTime );

    const auto HugeResult = World.FixedTick( 1.0e300 );

    LUMEN_CHECK_HAS_ERROR( HugeResult );
    LUMEN_CHECK_EQ( HugeResult.Error(), EWorldTickError::InvalidDeltaTime );

    /**
     * INFO: A rejected delta produces no tick at all: the frame index does not advance.
     */
    LUMEN_CHECK_EQ( World.GetFrameIndex(), 0ULL );

    LUMEN_CHECK_HAS_VALUE( World.Tick( 0.016 ) );
    LUMEN_CHECK_EQ( World.GetFrameIndex(), 1ULL );
}

} // namespace Lumen

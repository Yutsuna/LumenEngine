/*
 * @file ActorRefTests.cpp
 * @brief Functional tests for FActorRef.
 */

#include <Actor/Actor.hpp>
#include <Actor/ActorMessage.hpp>
#include <Actor/ActorRegistry.hpp>
#include <Actor/ActorTypes.hpp>

#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    [[nodiscard]] FActorId AllocateActorIdForTest ()
    {
        const TExpected<FActorId, EActorSpawnError> Result = Internal::FActorRegistry::AllocateId();
        LUMEN_CHECK_HAS_VALUE( Result );
        return *Result;
    }

} // namespace

/**
 * Test actor fixture
 */

/** @brief Minimal actor recording received messages. */
class FRefProbeActor final : public AActor
{
    LUMEN_ACTOR_BODY ( FRefProbeActor );

public:

    explicit FRefProbeActor ( const FActorId InId ) noexcept : AActor( InId )
    {
        /**
         *
         */
    }

    void Receive ( const FMessage &InMessage ) noexcept override
    {
        ReceivedTypes.push_back( static_cast<UInt32>( InMessage.Type ) );
    }

    [[nodiscard]] const TVector<UInt32> &GetReceivedTypes () const noexcept
    {
        return ReceivedTypes;
    }

private:

    TVector<UInt32> ReceivedTypes;
};

/**
 * Construction
 */

LUMEN_TEST( FActorRef_Construct, DefaultRefIsInvalid )
{
    const FActorId DefaultId = 0ULL;

    const FActorRef Ref;

    LUMEN_CHECK_EQ( Ref.GetId(), DefaultId );
    LUMEN_CHECK_FALSE( Ref.IsValid() );
}

LUMEN_TEST( FActorRef_Construct, FromExplicitIdIsValid )
{
    const FActorId ActorId = AllocateActorIdForTest();

    const FActorRef Ref( ActorId );

    LUMEN_CHECK_EQ( Ref.GetId(), ActorId );
    LUMEN_CHECK_TRUE( Ref.IsValid() );
}

LUMEN_TEST( FActorRef_Construct, FromNullActorIsInvalid )
{
    const FActorRef Ref( static_cast<AActor *>( nullptr ) );

    LUMEN_CHECK_EQ( Ref.GetId(), 0ULL );
    LUMEN_CHECK_FALSE( Ref.IsValid() );
}

LUMEN_TEST( FActorRef_Construct, FromLiveActorCapturesItsId )
{
    FRefProbeActor Actor( AllocateActorIdForTest() );

    const FActorRef Ref( &Actor );

    LUMEN_CHECK_EQ( Ref.GetId(), Actor.GetId() );
    LUMEN_CHECK_TRUE( Ref.IsValid() );
}

/**
 * Comparison
 */

LUMEN_TEST( FActorRef_Compare, OrdersAndEquatesById )
{
    const FActorRef Empty  = FActorRef{};
    const FActorRef Lower  = FActorRef( 100ULL );
    const FActorRef Higher = FActorRef( 200ULL );

    LUMEN_CHECK_TRUE( Lower == FActorRef( 100ULL ) );
    LUMEN_CHECK_FALSE( Lower == Higher );
    LUMEN_CHECK_TRUE( Lower != Higher );
    LUMEN_CHECK_TRUE( Lower < Higher );
    LUMEN_CHECK_TRUE( Higher > Lower );
    LUMEN_CHECK_TRUE( Empty != Lower );
}

LUMEN_TEST( FActorRef_Copy, KeepsCopiedIdentity )
{
    const FActorRef Source( 3004ULL );
    const FActorRef Copy = Source;

    LUMEN_CHECK_EQ( Copy.GetId(), Source.GetId() );
    LUMEN_CHECK_TRUE( Copy == Source );
}

/**
 * Routing
 */

LUMEN_TEST( FActorRef_Routing, DeadReferenceDropsMessages )
{
    const FActorId ActorId     = AllocateActorIdForTest();
    const FActorId BystanderId = AllocateActorIdForTest();

    FActorRef DyingRef;
    {
        FRefProbeActor DyingActor( ActorId );
        DyingRef = DyingActor.GetRef();
        LUMEN_CHECK_HAS_VALUE( DyingRef.EnqueueMessage( FMessage::Make( 1U, 0ULL ) ) );
        DyingActor.RunFrame( 0.0, 0U );
        LUMEN_CHECK_EQ( DyingActor.GetReceivedTypes().size(), 1ULL );
    }

    LUMEN_CHECK_TRUE( DyingRef.IsValid() );
    LUMEN_CHECK_HAS_ERROR( DyingRef.EnqueueMessage( FMessage::Make( 2U, 0ULL ) ) );

    FRefProbeActor BystanderActor( BystanderId );
    BystanderActor.RunFrame( 0.0, 0U );
    LUMEN_CHECK_EQ( BystanderActor.GetReceivedTypes().size(), 0ULL );
}

LUMEN_TEST( FActorRef_Routing, UnknownIdIsSilentlyDiscarded )
{
    const FActorId UnknownId = 3999ULL;

    FRefProbeActor BystanderActor( AllocateActorIdForTest() );
    const FActorRef UnknownRef( UnknownId );

    LUMEN_CHECK_HAS_ERROR( UnknownRef.EnqueueMessage( FMessage::Make( 7U, 0ULL ) ) );

    BystanderActor.RunFrame( 0.0, 0U );

    LUMEN_CHECK_EQ( BystanderActor.GetReceivedTypes().size(), 0ULL );
    LUMEN_CHECK_TRUE( UnknownRef.IsValid() );
}

} // namespace Lumen

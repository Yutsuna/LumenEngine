/**
 * @file SpatialActorTests.cpp
 * @brief Contracts for TSpatialActor context injection and the atomic spatial spawn order.
 */

#include <Tests/UnitTest.hpp>
#include <World/SpatialActor.hpp>
#include <World/World.hpp>

#include <AllocationTracking.hpp>

namespace Lumen
{

namespace
{

    struct FSpatialProbeState final
    {
        FWorld *World                    = nullptr;
        UInt32 SpawnCalls                = 0U;
        Bool bRegisteredAtSpawn          = false;
        Maths::FMat4x4f CommittedAtSpawn = Maths::FMat4x4f::Identity();
        Maths::FMat4x4f OverrideInSpawn  = Maths::FMat4x4f::Identity();
        Bool bOverrideInSpawn            = false;
    };

    class FSpatialProbeActor final : public TSpatialActor<FSpatialProbeActor>
    {
    public:

        using Messages = TMessageList<>;

        FSpatialProbeActor ( const FActorContext &InContext, FSpatialProbeState *InState ) noexcept
            : TSpatialActor( InContext ), State( InState )
        {
        }

        void OnSpawn () noexcept
        {
            ++State->SpawnCalls;

            const FSpatialCommittedView Committed = State->World->GetSpatialRegistry().GetCommittedView();

            for ( USize Index = 0ULL; Index < Committed.EntityIDs.size(); ++Index )
            {
                if ( Committed.EntityIDs[Index] == GetId() )
                {
                    State->bRegisteredAtSpawn = true;
                    State->CommittedAtSpawn   = Committed.Transforms[Index];
                    break;
                }
            }

            if ( State->bOverrideInSpawn )
            {
                SetTransform( State->OverrideInSpawn );
            }
        }

        void PublishTransform ( const Maths::FMat4x4f &InTransform ) noexcept
        {
            SetTransform( InTransform );
        }

    private:

        FSpatialProbeState *State = nullptr;
    };

    [[nodiscard]] FWorldDesc MakeSpatialWorldDesc () noexcept
    {
        FWorldDesc Desc;
        Desc.WorkerCount = 1U;
        Desc.MaxActors   = 4ULL;

        return Desc;
    }

    [[nodiscard]] const Maths::FMat4x4f *FindCommittedTransform ( FWorld &InWorld, const FActorId InActorId ) noexcept
    {
        const FSpatialCommittedView Committed = InWorld.GetSpatialRegistry().GetCommittedView();

        for ( USize Index = 0ULL; Index < Committed.EntityIDs.size(); ++Index )
        {
            if ( Committed.EntityIDs[Index] == InActorId )
            {
                return &Committed.Transforms[Index];
            }
        }

        return nullptr;
    }

} // namespace

LUMEN_INTEGRATION_TEST( TSpatialActor, InitialTransformIsCommittedBeforeOnSpawn )
{
    FSpatialProbeState State;

    FWorld World( MakeSpatialWorldDesc() );
    State.World = &World;

    const Maths::FMat4x4f InitialTransform = Maths::FMat4x4f::Translate( Maths::FVec3f{ 1.0F, 2.0F, 3.0F } );
    const auto Spawned                     = World.SpawnSpatialActor<FSpatialProbeActor>( InitialTransform, &State );

    LUMEN_CHECK_HAS_VALUE( Spawned );
    LUMEN_CHECK_EQ( State.SpawnCalls, 1U );
    LUMEN_CHECK_TRUE( State.bRegisteredAtSpawn );
    LUMEN_CHECK_TRUE( State.CommittedAtSpawn == InitialTransform );
}

LUMEN_INTEGRATION_TEST( TSpatialActor, OnSpawnTransformOverridesTheInitialOne )
{
    FSpatialProbeState State;

    FWorld World( MakeSpatialWorldDesc() );
    State.World            = &World;
    State.bOverrideInSpawn = true;
    State.OverrideInSpawn  = Maths::FMat4x4f::Translate( Maths::FVec3f{ 9.0F, 0.0F, 0.0F } );

    const auto Spawned = World.SpawnSpatialActor<FSpatialProbeActor>( Maths::FMat4x4f::Identity(), &State );

    LUMEN_CHECK_HAS_VALUE( Spawned );

    const Maths::FMat4x4f *Committed = FindCommittedTransform( World, ( *Spawned )->GetId() );

    LUMEN_CHECK_TRUE( Committed != nullptr );
    LUMEN_CHECK_TRUE( *Committed == State.OverrideInSpawn );
}

LUMEN_INTEGRATION_TEST( TSpatialActor, OnSpawnIsNotCalledWhenSpatialRegistrationFails )
{
    /**
     * INFO: Capacity rollback itself is covered by FWorld_Capacity.SpatialSpawnRollsBackWhenRegistryIsFull;
     *       this pins the new order only: with registration-then-activation, OnSpawn never runs on failure.
     */
    FSpatialProbeState State;

    FWorldDesc Desc;
    Desc.WorkerCount = 1U;
    Desc.MaxActors   = 1ULL;

    FWorld World( Desc );
    State.World = &World;

    LUMEN_CHECK_HAS_VALUE( World.GetSpatialRegistry().RegisterSpatialEntity( 0x0000'0000'0BAD'0002ULL ) );

    const auto Spawned = World.SpawnSpatialActor<FSpatialProbeActor>( Maths::FMat4x4f::Identity(), &State );

    LUMEN_CHECK_HAS_ERROR( Spawned );
    LUMEN_CHECK_EQ( Spawned.Error(), EActorSpawnError::SpatialRegistrationFailed );
    LUMEN_CHECK_EQ( State.SpawnCalls, 0U );
}

LUMEN_INTEGRATION_TEST( TSpatialActor, SetTransformSkipsIdenticalMatrix )
{
    /**
     * INFO: Deduplication has no counting surface (publication sequences advance every tick), so it is proven
     *       by absence of write: perturb the committed transform externally, republish the actor's last matrix,
     *       and observe that the committed value is untouched. A genuinely new matrix is written.
     */
    FSpatialProbeState State;

    FWorld World( MakeSpatialWorldDesc() );
    State.World = &World;

    const Maths::FMat4x4f InitialTransform = Maths::FMat4x4f::Translate( Maths::FVec3f{ 1.0F, 0.0F, 0.0F } );
    const auto Spawned                     = World.SpawnSpatialActor<FSpatialProbeActor>( InitialTransform, &State );

    LUMEN_CHECK_HAS_VALUE( Spawned );

    /**
     * INFO: Establish the actor-side last matrix first (the spawn commits the initial transform itself).
     */
    ( *Spawned )->PublishTransform( InitialTransform );

    const Maths::FMat4x4f Perturbed = Maths::FMat4x4f::Translate( Maths::FVec3f{ 5.0F, 0.0F, 0.0F } );
    World.GetSpatialRegistry().UpdateTransform( ( *Spawned )->GetId(), Perturbed );

    ( *Spawned )->PublishTransform( InitialTransform );

    const Maths::FMat4x4f *AfterIdentical = FindCommittedTransform( World, ( *Spawned )->GetId() );

    LUMEN_CHECK_TRUE( AfterIdentical != nullptr );
    LUMEN_CHECK_TRUE( *AfterIdentical == Perturbed );

    const Maths::FMat4x4f NewTransform = Maths::FMat4x4f::Translate( Maths::FVec3f{ 7.0F, 0.0F, 0.0F } );
    ( *Spawned )->PublishTransform( NewTransform );

    const Maths::FMat4x4f *AfterNew = FindCommittedTransform( World, ( *Spawned )->GetId() );

    LUMEN_CHECK_TRUE( AfterNew != nullptr );
    LUMEN_CHECK_TRUE( *AfterNew == NewTransform );
}

LUMEN_INTEGRATION_TEST( TSpatialActor, ReservedTransformUpdatesDoNotAllocate )
{
    FSpatialProbeState State;
    FWorld World( MakeSpatialWorldDesc() );
    State.World = &World;

    const Maths::FMat4x4f InitialTransform = Maths::FMat4x4f::Identity();
    const Maths::FMat4x4f TargetTransform  = Maths::FMat4x4f::Translate( Maths::FVec3f{ 3.0F, 0.0F, 0.0F } );
    const auto Spawned                     = World.SpawnSpatialActor<FSpatialProbeActor>( InitialTransform, &State );
    LUMEN_CHECK_HAS_VALUE( Spawned );

    UInt64 AllocationCount = 0ULL;
    {
        const FAllocationTrackingScope Tracking;
        for ( UInt32 Index = 0U; Index < 1000U; ++Index )
        {
            ( *Spawned )->PublishTransform( Index % 2U == 0U ? TargetTransform : InitialTransform );
        }
        AllocationCount = Tracking.GetCount();
    }

    LUMEN_CHECK_EQ( AllocationCount, 0ULL );
    const Maths::FMat4x4f *Committed = FindCommittedTransform( World, ( *Spawned )->GetId() );
    LUMEN_CHECK_TRUE( Committed != nullptr );
    LUMEN_CHECK_TRUE( *Committed == InitialTransform );
}

LUMEN_INTEGRATION_TEST( TSpatialActor, TransformPublishedBeforeRegistrationIsRepublishedAfter )
{
    FSpatialProbeState State;

    FWorld World( MakeSpatialWorldDesc() );
    State.World = &World;

    /**
     * INFO: A plain (non-spatial) spawn constructs the actor with a context but registers nothing: publishing
     *       before manual registration must not record the dedup state, so the identical matrix republishes.
     */
    const auto Spawned = World.SpawnActor<FSpatialProbeActor>( &State );

    LUMEN_CHECK_HAS_VALUE( Spawned );

    const Maths::FMat4x4f Target = Maths::FMat4x4f::Translate( Maths::FVec3f{ 3.0F, 0.0F, 0.0F } );

    ( *Spawned )->PublishTransform( Target );

    LUMEN_CHECK_HAS_VALUE( World.GetSpatialRegistry().RegisterSpatialEntity( ( *Spawned )->GetId() ) );

    ( *Spawned )->PublishTransform( Target );

    const Maths::FMat4x4f *Committed = FindCommittedTransform( World, ( *Spawned )->GetId() );

    LUMEN_CHECK_TRUE( Committed != nullptr );
    LUMEN_CHECK_TRUE( *Committed == Target );
}

} // namespace Lumen

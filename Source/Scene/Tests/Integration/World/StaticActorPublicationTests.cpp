/**
 * @file StaticActorPublicationTests.cpp
 * @brief Publication contract for AStaticActor descriptive spawns.
 */

#include <Tests/UnitTest.hpp>

#include <Actor/StaticActor.hpp>
#include <World/World.hpp>

namespace Lumen
{

namespace
{

    static_assert( Concepts::CSpatialActor<AStaticActor>, "AStaticActor must satisfy the spatial spawn trait." );

    [[nodiscard]] FWorldDesc MakeStaticActorWorldDesc () noexcept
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

LUMEN_INTEGRATION_TEST( AStaticActor, InitialTransformIsCommittedBySpatialSpawn )
{
    /**
     * INFO: SpawnSpatialActor returns only after registration, initial-transform commit and activation: a
     *       non-Active actor is rolled back inside the recipe, so value + Active lifecycle + the committed
     *       matrix together prove the initial transform was published by the spawn itself.
     */
    FWorld World( MakeStaticActorWorldDesc() );

    const Maths::FMat4x4f InitialTransform = Maths::FMat4x4f::Translate( Maths::FVec3f{ 1.0F, 2.0F, 3.0F } );
    const auto Spawned                     = World.SpawnSpatialActor<AStaticActor>( InitialTransform );

    LUMEN_CHECK_HAS_VALUE( Spawned );
    LUMEN_CHECK_TRUE( ( *Spawned )->GetLifecycle() == EActorLifecycle::Active );

    const Maths::FMat4x4f *Committed = FindCommittedTransform( World, ( *Spawned )->GetId() );

    LUMEN_CHECK_TRUE( Committed != nullptr );
    LUMEN_CHECK_TRUE( *Committed == InitialTransform );
}

} // namespace Lumen

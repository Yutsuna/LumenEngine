/*
 * @file WorldSpatialRegistryTests.cpp
 * @brief Functional tests for FSpatialRegistry.
 */

#include <World/WorldSpatialRegistry.hpp>

#include <Thread/Thread.hpp>

#include <Maths/Matrix.hpp>
#include <Maths/Vec.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

/**
 * Test helpers
 */

namespace
{

    /**
    * @brief Wraps the shared registry with a defensive cleanup helper: each test
            wipes every id it registered, then flushes one final snapshot, leaving
            the singleton pristine for the following cases. The destructor keeps
            this discipline even when an assertion aborts the test body halfway.
     */
    struct FRegistrySession
    {
        FSpatialRegistry &Registry = FSpatialRegistry::Get();
        TVector<FActorId> TrackedIds;

        ~FRegistrySession ()
        {
            Cleanup();
        }

        void TrackRegister ( const FActorId InId )
        {
            LUMEN_CHECK_HAS_VALUE( Registry.RegisterSpatialEntity( InId ) );
            TrackedIds.push_back( InId );
        }

        void Cleanup () const
        {
            for ( const FActorId EntityId : TrackedIds )
            {
                Registry.UnregisterSpatialEntity( EntityId );
            }

            Registry.Publish();
            Registry.SwapReadBuffers();
        }
    };

    [[nodiscard]] Maths::FMat4x4f MakeTranslation ( const Float32 InX, const Float32 InY, const Float32 InZ ) noexcept
    {
        return Maths::FMat4x4f::Translate( Maths::FVec3f{ InX, InY, InZ } );
    }

} // namespace

/**
 * Singleton
 */

LUMEN_TEST( FSpatialRegistry_Singleton, AlwaysReturnsSameInstance )
{
    FSpatialRegistry &First  = FSpatialRegistry::Get();
    FSpatialRegistry &Second = FSpatialRegistry::Get();

    LUMEN_CHECK_TRUE( &First == &Second );
}

/**
 * Register
 */

LUMEN_TEST( FSpatialRegistry_Register, PublishesEntityWithInitialTransform )
{
    FRegistrySession Session;
    Session.Cleanup();

    constexpr FActorId EntityId = 7001ULL;

    /** INFO: Registration is invisible until a publication is swapped in. */
    LUMEN_CHECK_HAS_VALUE( Session.Registry.RegisterSpatialEntity( EntityId ) );
    Session.TrackedIds.push_back( EntityId );

    LUMEN_CHECK_TRUE( Session.Registry.GetReadSnapshot().EntityIDs.empty() );

    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    const FSpatialSnapshotView Snapshot = Session.Registry.GetReadSnapshot();

    LUMEN_CHECK_EQ( Snapshot.EntityIDs.size(), 1ULL );
    LUMEN_CHECK_EQ( Snapshot.EntityIDs[0], EntityId );
    LUMEN_CHECK_TRUE( Snapshot.Transforms[0] == Maths::FMat4x4f::Identity() );

    Session.Cleanup();
}

LUMEN_TEST( FSpatialRegistry_Register, IgnoresDuplicateRegistrations )
{
    FRegistrySession Session;
    Session.Cleanup();

    constexpr FActorId EntityId = 7002ULL;

    /** INFO: The first registration is tracked; the duplicate goes through the plain API. */
    Session.TrackRegister( EntityId );
    LUMEN_CHECK_HAS_VALUE( Session.Registry.RegisterSpatialEntity( EntityId ) );
    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    const FSpatialSnapshotView Snapshot = Session.Registry.GetReadSnapshot();

    LUMEN_CHECK_EQ( Snapshot.EntityIDs.size(), 1ULL );
    LUMEN_CHECK_EQ( Snapshot.EntityIDs[0], EntityId );

    Session.Cleanup();
}

LUMEN_TEST( FSpatialRegistry_Register, KeepsRegistrationOrder )
{
    FRegistrySession Session;
    Session.Cleanup();

    constexpr FActorId FirstId  = 7003ULL;
    constexpr FActorId SecondId = 7004ULL;
    constexpr FActorId ThirdId  = 7005ULL;

    Session.TrackRegister( FirstId );
    Session.TrackRegister( SecondId );
    Session.TrackRegister( ThirdId );

    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    const FSpatialSnapshotView Snapshot = Session.Registry.GetReadSnapshot();

    LUMEN_CHECK_EQ( Snapshot.EntityIDs.size(), 3ULL );
    LUMEN_CHECK_EQ( Snapshot.EntityIDs[0], FirstId );
    LUMEN_CHECK_EQ( Snapshot.EntityIDs[1], SecondId );
    LUMEN_CHECK_EQ( Snapshot.EntityIDs[2], ThirdId );

    Session.Cleanup();
}

/**
 * UpdateTransform
 */

LUMEN_TEST( FSpatialRegistry_UpdateTransform, RoundTripsPublishedValue )
{
    FRegistrySession Session;
    Session.Cleanup();

    constexpr FActorId EntityId = 7006ULL;

    Session.TrackRegister( EntityId );

    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    const Maths::FMat4x4f TargetTransform = MakeTranslation( 1.0F, 2.0F, 3.0F );

    Session.Registry.UpdateTransform( EntityId, TargetTransform );
    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    const FSpatialSnapshotView Snapshot = Session.Registry.GetReadSnapshot();

    LUMEN_CHECK_EQ( Snapshot.EntityIDs.size(), 1ULL );
    LUMEN_CHECK_TRUE( Snapshot.Transforms[0] == TargetTransform );

    Session.Cleanup();
}

LUMEN_TEST( FSpatialRegistry_UpdateTransform, UnknownEntityIsHarmless )
{
    FRegistrySession Session;
    Session.Cleanup();

    constexpr FActorId EntityId  = 7007ULL;
    constexpr FActorId MissingId = 7999ULL;

    Session.TrackRegister( EntityId );
    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    Session.Registry.UpdateTransform( MissingId, MakeTranslation( 9.0F, 9.0F, 9.0F ) );
    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    const FSpatialSnapshotView Snapshot = Session.Registry.GetReadSnapshot();

    LUMEN_CHECK_EQ( Snapshot.EntityIDs.size(), 1ULL );
    LUMEN_CHECK_TRUE( Snapshot.Transforms[0] == Maths::FMat4x4f::Identity() );

    Session.Cleanup();
}

/**
 * Unregister
 */

LUMEN_TEST( FSpatialRegistry_Unregister, ShiftsTailIntoVacantIndex )
{
    /**
     * INFO: Removal performs a swap of the last entity into the removed slot;
            the data must travel with the id it belongs to.
     */
    FRegistrySession Session;
    Session.Cleanup();

    constexpr FActorId HeadId = 7008ULL;
    constexpr FActorId MidId  = 7009ULL;
    constexpr FActorId TailId = 7010ULL;

    Session.TrackRegister( HeadId );
    Session.TrackRegister( MidId );
    Session.TrackRegister( TailId );

    const Maths::FMat4x4f MidTransform  = MakeTranslation( 1.0F, 0.0F, 0.0F );
    const Maths::FMat4x4f TailTransform = MakeTranslation( 0.0F, 2.0F, 0.0F );

    Session.Registry.UpdateTransform( MidId, MidTransform );
    Session.Registry.UpdateTransform( TailId, TailTransform );
    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    Session.Registry.UnregisterSpatialEntity( HeadId );

    /** INFO: The removal stays invisible until it is published. */
    LUMEN_CHECK_EQ( Session.Registry.GetReadSnapshot().EntityIDs.size(), 3ULL );

    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    const FSpatialSnapshotView Snapshot = Session.Registry.GetReadSnapshot();

    LUMEN_CHECK_EQ( Snapshot.EntityIDs.size(), 2ULL );
    LUMEN_CHECK_EQ( Snapshot.EntityIDs[0], TailId );
    LUMEN_CHECK_EQ( Snapshot.EntityIDs[1], MidId );
    LUMEN_CHECK_TRUE( Snapshot.Transforms[0] == TailTransform );
    LUMEN_CHECK_TRUE( Snapshot.Transforms[1] == MidTransform );

    /** INFO: Removing the tail entity keeps the remaining order untouched. */
    Session.Registry.UnregisterSpatialEntity( TailId );
    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    const FSpatialSnapshotView TailSnapshot = Session.Registry.GetReadSnapshot();

    LUMEN_CHECK_EQ( TailSnapshot.EntityIDs.size(), 1ULL );
    LUMEN_CHECK_EQ( TailSnapshot.EntityIDs[0], MidId );
    LUMEN_CHECK_TRUE( TailSnapshot.Transforms[0] == MidTransform );

    Session.Cleanup();
}

LUMEN_TEST( FSpatialRegistry_Unregister, KeepsSnapshotStaleUntilPublished )
{
    FRegistrySession Session;
    Session.Cleanup();

    constexpr FActorId EntityId = 7011ULL;

    Session.TrackRegister( EntityId );
    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    LUMEN_CHECK_EQ( Session.Registry.GetReadSnapshot().EntityIDs.size(), 1ULL );

    Session.Registry.UnregisterSpatialEntity( EntityId );

    LUMEN_CHECK_EQ( Session.Registry.GetReadSnapshot().EntityIDs.size(), 1ULL );

    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    LUMEN_CHECK_TRUE( Session.Registry.GetReadSnapshot().EntityIDs.empty() );

    Session.Cleanup();
}

/**
 * Snapshot
 */

LUMEN_TEST( FSpatialRegistry_Snapshot, PublishWithoutSwapKeepsOldSnapshot )
{
    FRegistrySession Session;
    Session.Cleanup();

    constexpr FActorId EntityId = 7012ULL;

    Session.TrackRegister( EntityId );
    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    const Maths::FMat4x4f TargetTransform = MakeTranslation( 4.0F, 5.0F, 6.0F );

    Session.Registry.UpdateTransform( EntityId, TargetTransform );
    Session.Registry.Publish();

    /** INFO: No reader swap happened, so the old identity must still be visible. */
    LUMEN_CHECK_TRUE( Session.Registry.GetReadSnapshot().Transforms[0] == Maths::FMat4x4f::Identity() );

    Session.Registry.SwapReadBuffers();

    LUMEN_CHECK_TRUE( Session.Registry.GetReadSnapshot().Transforms[0] == TargetTransform );

    Session.Cleanup();
}

LUMEN_TEST( FSpatialRegistry_Snapshot, LaterPublishesSurpassEarlierOnes )
{
    /**
     * INFO: The reader always gets the freshest publication; an intermediate
            publication without swap is superseded rather than queued.
     */
    FRegistrySession Session;
    Session.Cleanup();

    constexpr FActorId FirstId  = 7013ULL;
    constexpr FActorId SecondId = 7014ULL;

    Session.TrackRegister( FirstId );

    Session.Registry.Publish();

    Session.TrackRegister( SecondId );

    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    const FSpatialSnapshotView Snapshot = Session.Registry.GetReadSnapshot();

    LUMEN_CHECK_EQ( Snapshot.EntityIDs.size(), 2ULL );
    LUMEN_CHECK_EQ( Snapshot.EntityIDs[0], FirstId );
    LUMEN_CHECK_EQ( Snapshot.EntityIDs[1], SecondId );

    Session.Cleanup();
}

/**
 * Threading
 */

LUMEN_TEST( FSpatialRegistry_Threading, UpdatesAndPublishesConcurrently )
{
    FRegistrySession Session;
    Session.Cleanup();

    constexpr FActorId EntityIds[3] = { 7015ULL, 7016ULL, 7017ULL };
    constexpr Float32 FinalOffset   = 10.0F;

    for ( const FActorId EntityId : EntityIds )
    {
        Session.TrackRegister( EntityId );
    }

    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    FThread Producers[3];

    for ( USize Index = 0ULL; Index < 3ULL; ++Index )
    {
        Producers[Index] = FThread( [] ( const FActorId InEntityId ) noexcept -> void
        {
            constexpr Float32 ThreadFinalOffset = 10.0F;

            for ( Float32 Step = 1.0F; Step <= ThreadFinalOffset; Step += 1.0F )
            {
                FSpatialRegistry::Get().UpdateTransform( InEntityId, MakeTranslation( Step, Step, Step ) );
            }
        }, EntityIds[Index] );
    }

    FThread Consumer( [&] () noexcept -> void
    {
        for ( UInt32 Cycle = 0U; Cycle < 64U; ++Cycle )
        {
            FSpatialRegistry::Get().Publish();
            FSpatialRegistry::Get().SwapReadBuffers();
        }
    } );

    for ( FThread &Producer : Producers )
    {
        Producer.Join();
    }

    Consumer.Join();

    /** INFO: One final publication after joining captures the last writes. */
    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    const FSpatialSnapshotView Snapshot = Session.Registry.GetReadSnapshot();

    LUMEN_CHECK_EQ( Snapshot.EntityIDs.size(), 3ULL );

    FActorId ObservedSum = 0ULL;

    for ( const FActorId EntityId : Snapshot.EntityIDs )
    {
        ObservedSum += EntityId;
    }

    constexpr FActorId ExpectedSum = EntityIds[0] + EntityIds[1] + EntityIds[2];

    LUMEN_CHECK_EQ( ObservedSum, ExpectedSum );

    const Maths::FMat4x4f ExpectedTransform = MakeTranslation( FinalOffset, FinalOffset, FinalOffset );

    for ( FActorId EntityId : EntityIds )
    {
        const USize EntityIndex = [&] () -> USize
        {
            for ( USize SnapshotIndex = 0ULL; SnapshotIndex < Snapshot.EntityIDs.size(); ++SnapshotIndex )
            {
                if ( Snapshot.EntityIDs[SnapshotIndex] == EntityId )
                {
                    return SnapshotIndex;
                }
            }

            return 0ULL;
        }();

        LUMEN_CHECK_TRUE( Snapshot.Transforms[EntityIndex] == ExpectedTransform );
    }

    Session.Cleanup();
}

LUMEN_TEST( FSpatialRegistry_UpdateTransform, ConcurrentSameEntityWritesSerialize )
{
    FRegistrySession Session;
    Session.Cleanup();

    constexpr FActorId EntityId = 7020ULL;
    Session.TrackRegister( EntityId );
    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    constexpr UInt32 ThreadCount     = 4U;
    constexpr UInt32 WritesPerThread = 500U;

    const Maths::FMat4x4f ThreadTransforms[ThreadCount] = {
        MakeTranslation( 1.0F, 0.0F, 0.0F ),
        MakeTranslation( 0.0F, 2.0F, 0.0F ),
        MakeTranslation( 0.0F, 0.0F, 3.0F ),
        MakeTranslation( 4.0F, 4.0F, 4.0F ),
    };

    FThread Writers[ThreadCount];

    for ( UInt32 Index = 0U; Index < ThreadCount; ++Index )
    {
        Writers[Index] = FThread( [Index, EntityId, &ThreadTransforms] ()
        {
            for ( UInt32 Step = 0U; Step < WritesPerThread; ++Step )
            {
                FSpatialRegistry::Get().UpdateTransform( EntityId, ThreadTransforms[Index] );
            }
        } );
    }

    FThread Publisher( [] ()
    {
        for ( UInt32 Cycle = 0U; Cycle < 250U; ++Cycle )
        {
            FSpatialRegistry::Get().Publish();
            FSpatialRegistry::Get().SwapReadBuffers();
        }
    } );

    for ( FThread &Writer : Writers )
    {
        Writer.Join();
    }

    Publisher.Join();

    Session.Registry.Publish();
    Session.Registry.SwapReadBuffers();

    const FSpatialSnapshotView Snapshot = Session.Registry.GetReadSnapshot();

    LUMEN_CHECK_EQ( Snapshot.EntityIDs.size(), 1ULL );
    LUMEN_CHECK_EQ( Snapshot.EntityIDs[0], EntityId );

    /** INFO: After serialization the observed matrix must be one of the writes verbatim
     *        — never a torn / mixed matrix produced by two interleaved writers. */
    Bool bMatched = false;
    for ( UInt32 Index = 0U; Index < ThreadCount; ++Index )
    {
        if ( Snapshot.Transforms[0] == ThreadTransforms[Index] )
        {
            bMatched = true;
            break;
        }
    }

    LUMEN_CHECK_TRUE( bMatched );

    Session.Cleanup();
}

/**
 * Capacity
 */

LUMEN_TEST( FSpatialRegistry_Capacity, RejectsRegistrationBeyondReservedCapacity )
{
    FSpatialRegistry Registry( FSpatialRegistryCapacities{ .EntityCapacity = 2ULL } );

    LUMEN_CHECK_EQ( Registry.GetCapacities().EntityCapacity, 2ULL );
    LUMEN_CHECK_HAS_VALUE( Registry.RegisterSpatialEntity( 9101ULL ) );
    LUMEN_CHECK_HAS_VALUE( Registry.RegisterSpatialEntity( 9102ULL ) );

    const TExpected<void, ESpatialRegistryError> Overflow = Registry.RegisterSpatialEntity( 9103ULL );
    LUMEN_CHECK_HAS_ERROR( Overflow );
    LUMEN_CHECK_EQ( Overflow.Error(), ESpatialRegistryError::CapacityExceeded );
    LUMEN_CHECK_EQ( Registry.GetDroppedRegistrationCount(), 1ULL );

    Registry.Publish();
    Registry.SwapReadBuffers();

    LUMEN_CHECK_EQ( Registry.GetReadSnapshot().EntityIDs.size(), 2ULL );
}

LUMEN_TEST( FSpatialRegistry_View, PublishIsNoexceptAndSpansExpireAtSwap )
{
    FSpatialRegistry Registry( FSpatialRegistryCapacities{ .EntityCapacity = 2ULL } );

    static_assert( noexcept( Registry.Publish() ) );

    LUMEN_CHECK_HAS_VALUE( Registry.RegisterSpatialEntity( 9111ULL ) );
    Registry.Publish();
    Registry.SwapReadBuffers();

    const FSpatialSnapshotView View = Registry.GetReadSnapshot();
    LUMEN_CHECK_EQ( View.EntityIDs.size(), 1ULL );

    LUMEN_CHECK_HAS_VALUE( Registry.RegisterSpatialEntity( 9112ULL ) );
    Registry.Publish();

    /** INFO: The held view still points at the previously published slot. */
    LUMEN_CHECK_EQ( View.EntityIDs.size(), 1ULL );

    Registry.SwapReadBuffers();
    LUMEN_CHECK_EQ( Registry.GetReadSnapshot().EntityIDs.size(), 2ULL );
    LUMEN_CHECK_EQ( Registry.GetLastPublishedSequence(), 2ULL );
    LUMEN_CHECK_EQ( Registry.GetLastConsumedSequence(), 2ULL );
}

} // namespace Lumen

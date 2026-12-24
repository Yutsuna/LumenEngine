/**
 * @file WorldCapacityTests.cpp
 * @brief Tests structured spawn/destroy/queue failures and bounded outboxes.
 */

#include <Actor/ActorLifecycle.hpp>
#include <World/WorldTypes.hpp>

#include <Actor/Actor.hpp>
#include <Actor/ActorMessage.hpp>
#include <Actor/ActorRegistry.hpp>
#include <Actor/ActorTypes.hpp>
#include <Maths/Matrix.hpp>
#include <Tests/UnitTest.hpp>
#include <World/World.hpp>

namespace Lumen
{

namespace
{

    /**
     * @class FNoopActor
     * @brief Minimal actor used as a message target.
     */
    class FNoopActor final : public AActor
    {
        LUMEN_ACTOR_BODY ( FNoopActor );

    public:

        explicit FNoopActor ( const FActorId InId ) noexcept : AActor( InId )
        {
        }

        void Receive ( const FMessage & ) noexcept override
        {
        }
    };

    /**
     * @class FOutboxActor
     * @brief Emits twice in one task to exercise the bounded outbox.
     */
    class FOutboxActor final : public AActor
    {
        LUMEN_ACTOR_BODY ( FOutboxActor );

    public:

        FOutboxActor ( const FActorId InId, const FActorId InTarget, TAtomic<UInt32> *InResults ) noexcept
            : AActor( InId ), Target( InTarget ), Results( InResults )
        {
        }

        void Receive ( const FMessage & ) noexcept override
        {
        }

        void OnTick ( const Float64 ) noexcept override
        {
            const FMessage Message                        = FMessage::Make( 83U, GetId() );
            const TExpected<void, EActorSendError> First  = SendMessage( Target, Message );
            const TExpected<void, EActorSendError> Second = SendMessage( Target, Message );

            Results[0].store( First ? 0U : static_cast<UInt32>( First.Error() ) + 1U, std::memory_order_release );
            Results[1].store( Second ? 0U : static_cast<UInt32>( Second.Error() ) + 1U, std::memory_order_release );
        }

    private:

        FActorId Target          = InvalidActorId;
        TAtomic<UInt32> *Results = nullptr;
    };

} // namespace

LUMEN_TEST( FWorld_Capacity, SpawnBeyondMaxActorsIsStructured )
{
    FWorldDesc Desc;
    Desc.WorkerCount = 1U;
    Desc.MaxActors   = 1ULL;

    FWorld World( Desc );

    const TExpected<TSharedRef<FNoopActor>, EActorSpawnError> First = World.SpawnActor<FNoopActor>();
    LUMEN_CHECK_HAS_VALUE( First );

    const TExpected<TSharedRef<FNoopActor>, EActorSpawnError> Second = World.SpawnActor<FNoopActor>();
    LUMEN_CHECK_HAS_ERROR( Second );
    LUMEN_CHECK_EQ( Second.Error(), EActorSpawnError::WorldCapacityExceeded );
}

LUMEN_TEST( FWorld_Capacity, DestroyReportsInvalidAndUnknownIds )
{
    FWorld World;

    const TExpected<void, EActorDestroyError> Invalid = World.DestroyActor( InvalidActorId );
    LUMEN_CHECK_HAS_ERROR( Invalid );
    LUMEN_CHECK_EQ( Invalid.Error(), EActorDestroyError::InvalidActor );

    constexpr FActorId UnknownId                      = 0x0000'0000'0200'0000ULL;
    const TExpected<void, EActorDestroyError> Unknown = World.DestroyActor( UnknownId );
    LUMEN_CHECK_HAS_ERROR( Unknown );
    LUMEN_CHECK_EQ( Unknown.Error(), EActorDestroyError::UnknownActor );
}

LUMEN_TEST( FWorld_Capacity, DeferredQueueFullIsReportedAndPreviousCommandSurvives )
{
    FWorldDesc Desc;
    Desc.WorkerCount             = 1U;
    Desc.DeferredCommandCapacity = 1ULL;

    FWorld World( Desc );

    const TExpected<FActorRef, EActorSpawnError> First = World.SpawnActorDeferred<FNoopActor>();
    LUMEN_CHECK_HAS_VALUE( First );

    const TExpected<FActorRef, EActorSpawnError> Second = World.SpawnActorDeferred<FNoopActor>();
    LUMEN_CHECK_HAS_ERROR( Second );
    LUMEN_CHECK_EQ( Second.Error(), EActorSpawnError::DeferredQueueFull );

    const TExpected<FWorldTickResult, EWorldTickError> Tick = World.Tick( 0.0 );
    LUMEN_CHECK_HAS_VALUE( Tick );

    const UInt64 Before = Internal::FActorRegistry::GetDeadLetterCount( EActorSendError::ActorRetiring );
    const TExpected<void, EActorSendError> Routed = First->EnqueueMessage( FMessage::Make( 84U, 0ULL ) );
    LUMEN_CHECK_HAS_VALUE( Routed );
    LUMEN_CHECK_EQ( Internal::FActorRegistry::GetDeadLetterCount( EActorSendError::ActorRetiring ), Before );
}

LUMEN_TEST( FWorld_Capacity, OutboxFullRecordsStructuredDeadLetter )
{
    FWorldDesc Desc;
    Desc.WorkerCount         = 1U;
    Desc.ActorOutboxCapacity = 1ULL;
    Desc.EmissionCapacity    = 4ULL;

    FWorld World( Desc );
    auto TargetSpawn = World.SpawnActor<FNoopActor>();
    LUMEN_CHECK_HAS_VALUE( TargetSpawn );
    auto Target = *TargetSpawn;

    TAtomic<UInt32> Results[2] = { { 0U }, { 0U } };
    auto SenderSpawn           = World.SpawnActor<FOutboxActor>( Target->GetId(), Results );
    LUMEN_CHECK_HAS_VALUE( SenderSpawn );
    auto Sender = *SenderSpawn;

    const UInt64 Before = Internal::FActorRegistry::GetDeadLetterCount( EActorSendError::OutboxFull );

    const TExpected<FWorldTickResult, EWorldTickError> Tick = World.Tick( 0.0 );
    LUMEN_CHECK_HAS_VALUE( Tick );

    LUMEN_CHECK_EQ( Results[0].load( std::memory_order_acquire ), 0U );
    LUMEN_CHECK_EQ( Results[1].load( std::memory_order_acquire ), static_cast<UInt32>( EActorSendError::OutboxFull ) + 1U );
    LUMEN_CHECK_EQ( Internal::FActorRegistry::GetDeadLetterCount( EActorSendError::OutboxFull ) - Before, 1ULL );
    LUMEN_CHECK_EQ( Tick->RoutedMessageCount, 1ULL );
}

LUMEN_TEST( FWorld_Capacity, PendingSpawnsAreRetiredWhenWorldIsDestroyed )
{
    FActorId PendingId = InvalidActorId;

    {
        FWorld World;
        const TExpected<FActorRef, EActorSpawnError> Pending = World.SpawnActorDeferred<FNoopActor>();
        LUMEN_CHECK_HAS_VALUE( Pending );
        PendingId = Pending->GetId();
        /** INFO: No tick: the spawn command is still queued when the world dies. */
    }

    const UInt64 Before = Internal::FActorRegistry::GetDeadLetterCount( EActorSendError::StaleActor );
    const FActorRef Ref( PendingId );
    const TExpected<void, EActorSendError> Sent = Ref.EnqueueMessage( FMessage::Make( 85U, 0ULL ) );

    LUMEN_CHECK_HAS_ERROR( Sent );
    LUMEN_CHECK_EQ( Sent.Error(), EActorSendError::StaleActor );
    LUMEN_CHECK_EQ( Internal::FActorRegistry::GetDeadLetterCount( EActorSendError::StaleActor ) - Before, 1ULL );
}

LUMEN_TEST( FWorld_Capacity, SpatialSpawnRegistersAndAppliesInitialTransform )
{
    FWorldDesc Desc;
    Desc.WorkerCount = 1U;
    Desc.MaxActors   = 4ULL;

    FWorld World( Desc );

    const Maths::FMat4x4f Initial = Maths::FMat4x4f::Translate( Maths::FVec3f( 1.0F, 2.0F, 3.0F ) );
    const TExpected<TSharedRef<FNoopActor>, EActorSpawnError> Spawned = World.SpawnSpatialActor<FNoopActor>( Initial );
    LUMEN_CHECK_HAS_VALUE( Spawned );

    const FSpatialCommittedView Committed = World.GetSpatialRegistry().GetCommittedView();
    LUMEN_CHECK_EQ( Committed.EntityIDs.size(), 1ULL );
    LUMEN_CHECK_EQ( Committed.EntityIDs.front(), ( *Spawned )->GetId() );
    LUMEN_CHECK_TRUE( Committed.Transforms.front() == Initial );
}

LUMEN_TEST( FWorld_Capacity, ActorCountIncludesActorsWithoutAPosition )
{
    FWorld World( FWorldDesc{ .WorkerCount = 1U, .MaxActors = 4ULL } );
    LUMEN_CHECK_EQ( World.GetActorCount(), 0ULL );

    LUMEN_CHECK_HAS_VALUE( World.SpawnActor<FNoopActor>() );
    const auto Spatial = World.SpawnSpatialActor<FNoopActor>( Maths::FMat4x4f::Identity() );
    LUMEN_CHECK_HAS_VALUE( Spatial );
    LUMEN_CHECK_EQ( World.GetActorCount(), 2ULL );
    LUMEN_CHECK_EQ( World.GetSpatialRegistry().GetCommittedView().EntityIDs.size(), 1ULL );

    LUMEN_CHECK_HAS_VALUE( World.DestroyActor( ( *Spatial )->GetId() ) );
    LUMEN_CHECK_EQ( World.GetActorCount(), 1ULL );
    LUMEN_CHECK_EQ( World.GetSpatialRegistry().GetCommittedView().EntityIDs.size(), 0ULL );
}

LUMEN_TEST( FWorld_Capacity, SpatialSpawnRollsBackWhenRegistryIsFull )
{
    FWorldDesc Desc;
    Desc.WorkerCount = 1U;
    Desc.MaxActors   = 1ULL;

    FWorld World( Desc );

    /**
     * INFO: Fill the world's spatial registry (capacity follows MaxActors) with a foreign ID so
     *       the registration step of the spatial spawn recipe is the one that fails.
     */
    const TExpected<void, ESpatialRegistryError> Filled =
        World.GetSpatialRegistry().RegisterSpatialEntity( 0x0000'0000'0BAD'0001ULL );
    LUMEN_CHECK_HAS_VALUE( Filled );

    const TExpected<TSharedRef<FNoopActor>, EActorSpawnError> Spawned =
        World.SpawnSpatialActor<FNoopActor>( Maths::FMat4x4f::Identity() );
    LUMEN_CHECK_HAS_ERROR( Spawned );
    LUMEN_CHECK_EQ( Spawned.Error(), EActorSpawnError::SpatialRegistrationFailed );

    /**
     * INFO: The rolled-back actor must not leak world capacity nor a registry entry.
     */
    const TExpected<TSharedRef<FNoopActor>, EActorSpawnError> Replacement = World.SpawnActor<FNoopActor>();
    LUMEN_CHECK_HAS_VALUE( Replacement );
    LUMEN_CHECK_EQ( World.GetSpatialRegistry().GetCommittedView().EntityIDs.size(), 1ULL );
}

LUMEN_TEST( FWorld_Capacity, DefaultRenderingDerivesCapacitiesFromMaxActors )
{
    /**
     * INFO: The engaged default derives every zero field: transforms and meshes from MaxActors,
     *       cameras to 4, lights stay at zero. The characterization pin of the former implicit
     *       disabled default now lives in DisabledRenderingPublishesOnlyAnEmptyScene.
     */
    FWorldDesc Desc;
    Desc.WorkerCount = 1U;
    Desc.MaxActors   = 4ULL;

    FWorld World( Desc );
    LUMEN_CHECK_TRUE( World.IsRenderExtractionEnabled() );
    LUMEN_CHECK_EQ( World.GetMeshAttachmentCapacity(), 4ULL );

    const TExpected<TSharedRef<FNoopActor>, EActorSpawnError> Spawned =
        World.SpawnSpatialActor<FNoopActor>( Maths::FMat4x4f::Identity() );
    LUMEN_CHECK_HAS_VALUE( Spawned );
    LUMEN_CHECK_HAS_VALUE( World.PublishRenderSnapshot() );
}

LUMEN_TEST( FWorld_Capacity, DisabledRenderingPublishesOnlyAnEmptyScene )
{
    /**
     * INFO: A disengaged Rendering stores all-zero capacities: publishing an empty scene succeeds,
     *       but the first visible entity is a structured CapacityExceeded on Transform with
     *       Capacity 0 (the former implicit FWorldDesc{} default, now explicit).
     */
    FWorldDesc Desc;
    Desc.WorkerCount = 1U;
    Desc.MaxActors   = 4ULL;
    Desc.Rendering.Reset();

    FWorld World( Desc );
    LUMEN_CHECK_FALSE( World.IsRenderExtractionEnabled() );
    LUMEN_CHECK_HAS_VALUE( World.PublishRenderSnapshot() );

    const TExpected<TSharedRef<FNoopActor>, EActorSpawnError> Spawned =
        World.SpawnSpatialActor<FNoopActor>( Maths::FMat4x4f::Identity() );
    LUMEN_CHECK_HAS_VALUE( Spawned );

    const TExpected<FRenderSnapshotHeader, FRenderSnapshotError> Published = World.PublishRenderSnapshot();
    LUMEN_CHECK_HAS_ERROR( Published );
    LUMEN_CHECK_EQ( Published.Error().Code, ERenderSnapshotErrorCode::CapacityExceeded );
    LUMEN_CHECK_EQ( Published.Error().RecordType, ERenderSnapshotRecordType::Transform );
    LUMEN_CHECK_EQ( Published.Error().RequiredCount, 1ULL );
    LUMEN_CHECK_EQ( Published.Error().Capacity, 0ULL );
}

LUMEN_TEST( FWorldDesc_Validate, RejectsCapacitiesBeyondTheReserveBoundAndUnknownPolicies )
{
    FWorldDesc AtBound;
    AtBound.MaxActors = MaxWorldCapacity;
    LUMEN_CHECK_HAS_VALUE( AtBound.Validate() );

    FWorldDesc BeyondActors                             = AtBound;
    BeyondActors.MaxActors                              = MaxWorldCapacity + 1ULL;
    const TExpected<void, EWorldDescError> ActorsResult = BeyondActors.Validate();
    LUMEN_CHECK_TRUE( not ActorsResult and ActorsResult.Error() == EWorldDescError::CapacityOutOfRange );

    FWorldDesc BeyondMesh;
    BeyondMesh.Rendering.Emplace( FWorldRenderDesc{ .MeshCapacity = MaxWorldCapacity + 1ULL } );
    const TExpected<void, EWorldDescError> MeshResult = BeyondMesh.Validate();
    LUMEN_CHECK_TRUE( not MeshResult and MeshResult.Error() == EWorldDescError::CapacityOutOfRange );

    FWorldDesc UnknownPolicy;
    UnknownPolicy.TickFailurePolicy                     = static_cast<ETickFailurePolicy>( 99U );
    const TExpected<void, EWorldDescError> PolicyResult = UnknownPolicy.Validate();
    LUMEN_CHECK_TRUE( not PolicyResult and PolicyResult.Error() == EWorldDescError::InvalidTickFailurePolicy );

    /**
     * INFO: The constructor reserves from every scalar below unguarded, so the gate bounds them
     *       all: a deferred queue near USize max must fail validation, not terminate inside
     *       the noexcept FWorld constructor.
     */
    FWorldDesc BeyondDeferred;
    BeyondDeferred.DeferredCommandCapacity                = MaxWorldCapacity + 1ULL;
    const TExpected<void, EWorldDescError> DeferredResult = BeyondDeferred.Validate();
    LUMEN_CHECK_TRUE( not DeferredResult and DeferredResult.Error() == EWorldDescError::CapacityOutOfRange );

    FWorldDesc BeyondWorkers;
    BeyondWorkers.WorkerCount                            = MaxWorldWorkers + 1U;
    const TExpected<void, EWorldDescError> WorkersResult = BeyondWorkers.Validate();
    LUMEN_CHECK_TRUE( not WorkersResult and WorkersResult.Error() == EWorldDescError::CapacityOutOfRange );

    FWorldDesc BeyondPartition;
    BeyondPartition.PartitionConfig.MaxJournalRecords      = MaxWorldCapacity + 1ULL;
    const TExpected<void, EWorldDescError> PartitionResult = BeyondPartition.Validate();
    LUMEN_CHECK_TRUE( not PartitionResult and PartitionResult.Error() == EWorldDescError::CapacityOutOfRange );
}

} // namespace Lumen

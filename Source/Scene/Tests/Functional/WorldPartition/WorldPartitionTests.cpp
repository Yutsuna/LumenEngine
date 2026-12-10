/**
 * @file WorldPartitionTests.cpp
 * @brief Bounded cell membership, capacity, conflict and journal contracts.
 */

#include <WorldPartition/WorldPartition.hpp>
#include <WorldPartition/WorldPartitionTypes.hpp>

#include <Actor/ActorTypes.hpp>

#include <AllocationTracking.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    [[nodiscard]] FWorldPartitionConfig
    MakeConfig ( const USize InCells = 4ULL, const USize InActors = 8ULL, const USize InJournal = 16ULL ) noexcept
    {
        return FWorldPartitionConfig{ .MaxCells = InCells, .MaxAssignedActors = InActors, .MaxJournalRecords = InJournal };
    }

    [[nodiscard]] FActorId ProbeActor ( const USize InIndex ) noexcept
    {
        return MakeActorId( static_cast<UInt32>( InIndex ) + 100U, 5U );
    }

    [[nodiscard]] FPersistentActorId ProbePersistent ( const USize InIndex ) noexcept
    {
        return FPersistentActorId{ 1000ULL + static_cast<UInt64>( InIndex ) };
    }

} // namespace

LUMEN_TEST( FWorldPartitionConfig, PartialConfigurationIsRejected )
{
    const FWorldPartitionConfig Disabled;
    LUMEN_CHECK_HAS_VALUE( Disabled.Validate() );
    const FWorldPartitionConfig Partial{ .MaxCells = 2ULL, .MaxAssignedActors = 0ULL, .MaxJournalRecords = 2ULL };
    LUMEN_CHECK_HAS_ERROR( Partial.Validate() );
    LUMEN_CHECK_HAS_VALUE( MakeConfig().Validate() );
}

LUMEN_TEST( FWorldPartition, UnknownAndInvalidInputsAreRejected )
{
    FWorldPartition Partition;
    LUMEN_CHECK_FALSE( Partition.IsInitialized() );
    LUMEN_CHECK_HAS_ERROR( Partition.AssignActor( ProbeActor( 0ULL ), InvalidWorldCellId, ProbePersistent( 0ULL ) ) );
    LUMEN_CHECK_HAS_VALUE( Partition.Initialize( MakeConfig() ) );
    LUMEN_CHECK_TRUE( Partition.IsInitialized() );
    LUMEN_CHECK_HAS_ERROR( Partition.Initialize( MakeConfig() ) );
    LUMEN_CHECK_HAS_ERROR( Partition.AssignActor( ProbeActor( 0ULL ), InvalidWorldCellId, ProbePersistent( 0ULL ) ) );
    LUMEN_CHECK_HAS_ERROR( Partition.AssignActor( ProbeActor( 0ULL ), FWorldCellId{ 1ULL }, InvalidPersistentActorId ) );
    LUMEN_CHECK_HAS_ERROR( Partition.LoadCell( FWorldCellId{ 99ULL }, 0ULL, 0ULL ) );
    LUMEN_CHECK_HAS_ERROR( Partition.UnloadCell( FWorldCellId{ 99ULL }, 0ULL, 0ULL ) );
    LUMEN_CHECK_FALSE( Partition.IsActorDormant( ProbeActor( 0ULL ) ) );
}

LUMEN_TEST( FWorldPartition, AssignmentLoadUnloadAndJournalAreCanonical )
{
    FWorldPartition Partition;
    LUMEN_CHECK_HAS_VALUE( Partition.Initialize( MakeConfig() ) );
    const FWorldCellId CellA{ 7ULL };
    const FWorldCellId CellB{ 3ULL };
    LUMEN_CHECK_HAS_VALUE( Partition.AssignActor( ProbeActor( 0ULL ), CellA, ProbePersistent( 0ULL ) ) );
    LUMEN_CHECK_HAS_VALUE( Partition.AssignActor( ProbeActor( 1ULL ), CellA, ProbePersistent( 1ULL ) ) );
    LUMEN_CHECK_HAS_VALUE( Partition.AssignActor( ProbeActor( 2ULL ), CellB, ProbePersistent( 2ULL ) ) );

    LUMEN_CHECK_HAS_ERROR( Partition.AssignActor( ProbeActor( 0ULL ), CellB, ProbePersistent( 0ULL ) ) );
    LUMEN_CHECK_HAS_ERROR( Partition.AssignActor( ProbeActor( 3ULL ), CellB, ProbePersistent( 0ULL ) ) );
    LUMEN_CHECK_EQ( Partition.GetStats().Conflicts, 1ULL );

    LUMEN_CHECK_TRUE( Partition.IsActorDormant( ProbeActor( 0ULL ) ) );
    LUMEN_CHECK_EQ( Partition.FindActorCell( ProbeActor( 0ULL ) ).ValueOr( InvalidWorldCellId ), CellA );
    LUMEN_CHECK_EQ( Partition.FindActorPersistentId( ProbeActor( 2ULL ) ).ValueOr( InvalidPersistentActorId ),
                    ProbePersistent( 2ULL ) );
    LUMEN_CHECK_EQ( Partition.FindActorByPersistentId( ProbePersistent( 1ULL ) ).ValueOr( InvalidActorId ), ProbeActor( 1ULL ) );

    FActorId CellMembers[4]{};
    const USize Count = Partition.GetCellActors( CellA, TSpan<FActorId>( CellMembers, 4ULL ) );
    LUMEN_CHECK_EQ( Count, 2ULL );

    LUMEN_CHECK_HAS_ERROR( Partition.UnloadCell( CellA, 0ULL, 0ULL ) );
    LUMEN_CHECK_HAS_VALUE( Partition.LoadCell( CellA, 3ULL, 11ULL ) );
    LUMEN_CHECK_FALSE( Partition.IsActorDormant( ProbeActor( 0ULL ) ) );
    LUMEN_CHECK_HAS_ERROR( Partition.LoadCell( CellA, 4ULL, 12ULL ) );
    LUMEN_CHECK_HAS_VALUE( Partition.UnloadCell( CellA, 5ULL, 13ULL ) );
    LUMEN_CHECK_TRUE( Partition.IsActorDormant( ProbeActor( 1ULL ) ) );

    const TSpan<const FPartitionJournalRecord> Journal = Partition.GetJournal();
    LUMEN_CHECK_EQ( Journal.size(), 5ULL );
    LUMEN_CHECK_EQ( Journal[0ULL].Kind, EPartitionCommandKind::AssignActor );
    LUMEN_CHECK_EQ( Journal[0ULL].PersistentId, ProbePersistent( 0ULL ) );
    LUMEN_CHECK_EQ( Journal[3ULL].Kind, EPartitionCommandKind::LoadCell );
    LUMEN_CHECK_EQ( Journal[3ULL].FrameIndex, 3ULL );
    LUMEN_CHECK_EQ( Journal[3ULL].SenderSequence, 11ULL );
    LUMEN_CHECK_EQ( Journal[4ULL].Kind, EPartitionCommandKind::UnloadCell );

    LUMEN_CHECK_HAS_VALUE( Partition.UnassignActor( ProbeActor( 0ULL ) ) );
    LUMEN_CHECK_FALSE( Partition.IsActorDormant( ProbeActor( 0ULL ) ) );
    LUMEN_CHECK_HAS_ERROR( Partition.UnassignActor( ProbeActor( 0ULL ) ) );
    LUMEN_CHECK_EQ( Partition.GetStats().AssignedActorCount, 2ULL );

    Partition.Clear();
    LUMEN_CHECK_EQ( Partition.GetJournal().size(), 0ULL );
    LUMEN_CHECK_TRUE( Partition.IsInitialized() );
}

LUMEN_TEST( FWorldPartition, UnassignSwapRemoveKeepsMovedActorIndexValid )
{
    FWorldPartition Partition;
    LUMEN_CHECK_HAS_VALUE( Partition.Initialize( MakeConfig() ) );
    const FWorldCellId CellA{ 7ULL };
    const FWorldCellId CellB{ 3ULL };
    for ( USize Index = 0ULL; Index < 3ULL; ++Index )
    {
        LUMEN_CHECK_HAS_VALUE(
            Partition.AssignActor( ProbeActor( Index ), Index == 0ULL ? CellA : CellB, ProbePersistent( Index ) ) );
    }
    LUMEN_CHECK_HAS_VALUE( Partition.LoadCell( CellA, 1ULL, 0ULL ) );
    LUMEN_CHECK_HAS_VALUE( Partition.LoadCell( CellB, 1ULL, 0ULL ) );

    /** INFO: Removing slot 0 swaps the tail actor into it; every lookup must follow the moved entry. */
    LUMEN_CHECK_HAS_VALUE( Partition.UnassignActor( ProbeActor( 0ULL ) ) );
    LUMEN_CHECK_EQ( Partition.FindActorCell( ProbeActor( 2ULL ) ).ValueOr( InvalidWorldCellId ), CellB );
    LUMEN_CHECK_EQ( Partition.FindActorPersistentId( ProbeActor( 2ULL ) ).ValueOr( InvalidPersistentActorId ),
                    ProbePersistent( 2ULL ) );
    LUMEN_CHECK_EQ( Partition.FindActorByPersistentId( ProbePersistent( 2ULL ) ).ValueOr( InvalidActorId ), ProbeActor( 2ULL ) );
    LUMEN_CHECK_FALSE( Partition.IsActorDormant( ProbeActor( 2ULL ) ) );

    LUMEN_CHECK_HAS_VALUE( Partition.UnassignActor( ProbeActor( 2ULL ) ) );
    LUMEN_CHECK_FALSE( Partition.FindActorCell( ProbeActor( 2ULL ) ).HasValue() );
    LUMEN_CHECK_EQ( Partition.GetStats().AssignedActorCount, 1ULL );
}

LUMEN_TEST( FWorldPartition, CapacityBoundariesNeverMutateOnFailure )
{
    FWorldPartition Partition;
    LUMEN_CHECK_HAS_VALUE( Partition.Initialize( MakeConfig( 1ULL, 1ULL, 1ULL ) ) );
    LUMEN_CHECK_HAS_VALUE( Partition.AssignActor( ProbeActor( 0ULL ), FWorldCellId{ 1ULL }, ProbePersistent( 0ULL ) ) );
    LUMEN_CHECK_HAS_ERROR( Partition.AssignActor( ProbeActor( 1ULL ), FWorldCellId{ 1ULL }, ProbePersistent( 1ULL ) ) );
    LUMEN_CHECK_HAS_ERROR( Partition.AssignActor( ProbeActor( 1ULL ), FWorldCellId{ 2ULL }, ProbePersistent( 1ULL ) ) );
    LUMEN_CHECK_HAS_ERROR( Partition.AssignActor( ProbeActor( 0ULL ), FWorldCellId{ 1ULL }, ProbePersistent( 0ULL ) ) );
    LUMEN_CHECK_HAS_ERROR( Partition.LoadCell( FWorldCellId{ 1ULL }, 0ULL, 0ULL ) );
    LUMEN_CHECK_EQ( Partition.GetJournal().size(), 1ULL );
    LUMEN_CHECK_TRUE( Partition.IsActorDormant( ProbeActor( 0ULL ) ) );
    LUMEN_CHECK_EQ( Partition.GetStats().DroppedCommands, 0ULL );
}

LUMEN_TEST( FWorldPartitionAllocation, ReservedCommandsAndJournalDoNotAllocate )
{
    FWorldPartition Partition;
    LUMEN_CHECK_HAS_VALUE( Partition.Initialize( MakeConfig( 8ULL, 8ULL, 8192ULL ) ) );
    for ( USize Index = 0ULL; Index < 4ULL; ++Index )
    {
        LUMEN_CHECK_HAS_VALUE(
            Partition.AssignActor( ProbeActor( Index ), FWorldCellId{ Index + 1ULL }, ProbePersistent( Index ) ) );
        LUMEN_CHECK_HAS_VALUE( Partition.LoadCell( FWorldCellId{ Index + 1ULL }, 0ULL, 0ULL ) );
    }

    const FAllocationTrackingScope Tracking;
    for ( UInt32 Round = 0U; Round < 100U; ++Round )
    {
        for ( USize Index = 0ULL; Index < 4ULL; ++Index )
        {
            static_cast<void>( Partition.UnloadCell( FWorldCellId{ Index + 1ULL }, Round, 0ULL ) );
            static_cast<void>( Partition.LoadCell( FWorldCellId{ Index + 1ULL }, Round, 1ULL ) );
        }
    }
    LUMEN_CHECK_EQ( Tracking.GetCount(), 0ULL );
}

} // namespace Lumen

/**
 * @file RHIDefragmenter.cpp
 * @brief Implements conservative defragmentation planning.
 */

#include "RHIDefragmenter.hpp"
#include <RHI/Memory/IRHIAllocationObserver.hpp>
#include <RHI/Types/RHITimeline.hpp>
#include <RHI/Utilities/RHIAlignment.hpp>
#include <RHI/Utilities/RHICheckedMath.hpp>

#include <Algo/Any.hpp>
#include <Algo/Sort.hpp>
#include <Templates/Hash.hpp>

/**
 * Public
 */

Lumen::RHI::FRHIDefragmenter::FRHIDefragmenter ( const FRHIObjectId InId ) noexcept
    : Identity( InId, FHash::TypeHash<FRHIDefragmenter>() )
{
    /* */
}

/* */

LUMEN_RHI_OBJECT_FORWARDERS( RHI, FRHIDefragmenter )

/* */

Lumen::TExpected<Lumen::RHI::FRHIDefragPlan, Lumen::RHI::FRHIError>
Lumen::RHI::FRHIDefragmenter::BuildPlan ( const TSpan<const FRHIAllocation> InAllocations ) noexcept
{
    TVector<FRHIAllocation> Sorted;
    Sorted.reserve( InAllocations.size() );

    for ( const FRHIAllocation &Allocation : InAllocations )
    {
        if ( not Allocation.IsValid() )
        {
            return MakeUnexpected<FRHIError>( MakeRHIInvalidMemory( "Invalid live allocation" ) );
        }
        Sorted.push_back( Allocation );
    }

    if ( Sorted.empty() )
    {
        return FRHIDefragPlan{};
    }
    Algo::Sort( Sorted, [] ( const FRHIAllocation &InLeft, const FRHIAllocation &InRight ) noexcept
    {
        if ( InLeft.Offset != InRight.Offset )
        {
            return InLeft.Offset < InRight.Offset;
        }
        return InLeft.Id.GetValue() < InRight.Id.GetValue();
    } );

    Bool bHasPrevious  = false;
    UInt64 PreviousEnd = 0ULL;
    for ( const FRHIAllocation &Allocation : Sorted )
    {
        const TOptional<UInt64> End = RHICheckedAdd( Allocation.Offset, Allocation.Size );
        if ( not End )
        {
            return MakeUnexpected<FRHIError>( MakeRHIInvalidMemory( "Live allocation range overflows" ) );
        }
        if ( bHasPrevious and Allocation.Offset < PreviousEnd )
        {
            return MakeUnexpected<FRHIError>( MakeRHIInvalidMemory( "Overlapping live allocations" ) );
        }
        PreviousEnd  = *End;
        bHasPrevious = true;
    }

    FRHIDefragPlan Plan;
    UInt64 Cursor = Sorted.front().Offset;
    for ( const FRHIAllocation &Allocation : Sorted )
    {
        const TOptional<UInt64> AlignedOffset = RHIAlignUp( Cursor, Allocation.Alignment );
        if ( not AlignedOffset )
        {
            return MakeUnexpected<FRHIError>( MakeRHIInvalidMemory( "Invalid defragmentation alignment" ) );
        }
        const TOptional<UInt64> End = RHICheckedAdd( *AlignedOffset, Allocation.Size );
        if ( not End )
        {
            return MakeUnexpected<FRHIError>( MakeRHIInvalidMemory( "Defragmentation range overflows" ) );
        }
        FRHIAllocation Destination = Allocation;
        Destination.Offset         = *AlignedOffset;
        if ( Destination.Offset != Allocation.Offset )
        {
            Plan.Moves.push_back(
                FRHIDefragMove{ .Source = Allocation, .Destination = Destination, .Completion = FRHITimelineValue{ 1ULL } } );
        }
        Cursor = *End;
    }
    const TOptional<UInt64> LastEnd = RHICheckedAdd( Sorted.back().Offset, Sorted.back().Size );
    if ( LastEnd and Cursor <= *LastEnd )
    {
        Plan.ReclaimedBytes = *LastEnd - Cursor;
    }
    return Plan;
}

/* */

Lumen::RHI::FRHIExpected Lumen::RHI::FRHIDefragmenter::Execute ( const FRHIDefragPlan &InPlan ) noexcept
{
    LUMEN_TRY_EXPECT_ERROR( InPlan.Validate() );

    if ( Algo::AnyOf( InPlan.Moves, [&InPlan] ( const FRHIDefragMove &InMove ) noexcept -> Bool
    {
        return not IsRHICompletionReached( InPlan.ObservedCompletion, InMove.Completion );
    } ) )
    {
        return MakeUnexpected<FRHIError>(
            MakeRHIInvalidState( ERHIErrorCondition::Memory, "Defragmentation source is still in use by the GPU" ) );
    }

    Algo::ForEach( InPlan.Moves, [] ( const FRHIDefragMove &Move )
    {
        GetRHIAllocationObserverRegistry().NotifyMoved( Move.Source, Move.Destination );
    } );

    return {};
}

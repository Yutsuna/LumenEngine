/**
 * @file RHITransientResourceAllocator.cpp
 * @brief Implements transient batches and disjoint-lifetime aliasing.
 */

#include "RHITransientResourceAllocator.hpp"
#include <Templates/Hash.hpp>

/**
 * Private
 */

namespace
{

/** @return True when an already placed range may be reused for the next request. */
Lumen::Bool CanAliasTransientRange ( const Lumen::RHI::FRHIResourceRequirements &InPlaced,
                                     const Lumen::RHI::FRHIResourceRequirements &InNext ) noexcept
{
    const Lumen::TOptional<Lumen::RHI::ERHIMemoryClass> &PlacedClass = InPlaced.PreferredMemoryClass;
    const Lumen::TOptional<Lumen::RHI::ERHIMemoryClass> &NextClass   = InNext.PreferredMemoryClass;
    if ( PlacedClass.HasValue() != NextClass.HasValue() )
    {
        return false;
    }
    if ( PlacedClass.HasValue() and *PlacedClass != *NextClass )
    {
        return false;
    }
    /** NOTE: Sizes and alignments are the validated values from ToAllocationDesc(). */
    return InNext.Size <= InPlaced.Size and InNext.Alignment <= InPlaced.Alignment;
}

} // namespace

/**
 * Public
 */

Lumen::RHI::FRHITransientResourceAllocator::FRHITransientResourceAllocator ( const FRHIObjectId InId,
                                                                             const UInt64 InCapacity ) noexcept
    : Identity( InId, FHash::TypeHash<FRHITransientResourceAllocator>() ), Allocator( InCapacity )
{
    /* */
}

/* */

LUMEN_RHI_OBJECT_FORWARDERS( RHI, FRHITransientResourceAllocator )

/* */

void Lumen::RHI::FRHITransientResourceAllocator::BeginBatch () noexcept
{
    bInBatch = true;
}

/* */

Lumen::TExpected<Lumen::TVector<Lumen::RHI::FRHITransientAllocation>, Lumen::RHI::FRHIError>
Lumen::RHI::FRHITransientResourceAllocator::Allocate ( const FRHITransientBatch &InBatch ) noexcept
{
    if ( not bInBatch )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidState( ERHIErrorCondition::Memory, "Transient batch is not active" ) );
    }

    LUMEN_TRY_EXPECT_ERROR( InBatch.Validate() );

    const USize RequestCount = InBatch.Requests.size();

    /**
     * INFO: ReusableFrom[Index] is the first request index whose placement may reuse the range placed for Index: one
     * past the last request (possibly Index itself) whose lifetime overlaps it, or Index when no lifetime overlaps it
     * (degenerate empty intervals overlap nothing, not even themselves). Precomputing the thresholds once keeps the
     * placement loop O(RequestCount^2) instead of rescanning every future lifetime for every placed range.
     */

    TVector<USize> ReusableFrom;
    ReusableFrom.reserve( RequestCount );
    for ( USize PlacedIndex = 0U; PlacedIndex < RequestCount; ++PlacedIndex )
    {
        USize LastOverlappingIndex   = PlacedIndex;
        Bool bHasOverlappingLifetime = false;
        for ( USize FutureIndex = PlacedIndex; FutureIndex < RequestCount; ++FutureIndex )
        {
            if ( InBatch.Requests[PlacedIndex].Lifetime.Overlaps( InBatch.Requests[FutureIndex].Lifetime ) )
            {
                LastOverlappingIndex    = FutureIndex;
                bHasOverlappingLifetime = true;
            }
        }
        ReusableFrom.push_back( bHasOverlappingLifetime ? LastOverlappingIndex + 1ULL : PlacedIndex );
    }

    TVector<FRHITransientAllocation> Results;
    TVector<FRHIResourceRequirements> PlacedRequirements;


    /**
     * NOTE: UInt8 flags, not Bool: TVector<Bool> is the bit-packed std::vector<bool> specialization.
     */

    TVector<UInt8> Released;
    Results.reserve( RequestCount );
    PlacedRequirements.reserve( RequestCount );
    Released.reserve( RequestCount );

    for ( USize RequestIndex = 0U; RequestIndex < RequestCount; ++RequestIndex )
    {

        const FRHITransientDesc &Request = InBatch.Requests[RequestIndex];
        for ( USize Index = 0U; Index < Results.size(); ++Index )
        {
            const Bool bCanAlias = Released[Index] == 0U and RequestIndex >= ReusableFrom[Index] and
                                   CanAliasTransientRange( PlacedRequirements[Index], Request.Requirements );
            if ( bCanAlias )
            {
                LUMEN_EXPECT( Freed, Allocator.Free( Results[Index].Allocation ) );
                Released[Index] = 1U;
            }
        }

        LUMEN_EXPECT( Allocation, Allocator.Allocate( *Request.Requirements.ToAllocationDesc() ) );

        Results.push_back( FRHITransientAllocation{ .Allocation = Allocation, .Lifetime = Request.Lifetime } );
        PlacedRequirements.push_back( Request.Requirements );
        Released.push_back( 0U );
    }
    return Results;
}

/* */

void Lumen::RHI::FRHITransientResourceAllocator::EndBatch () noexcept
{
    Allocator.Reset();
    bInBatch = false;
}

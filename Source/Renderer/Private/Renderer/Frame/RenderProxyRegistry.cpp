/**
 * @file RenderProxyRegistry.cpp
 * @brief Implements capacity-bounded, deterministic proxy snapshot synchronization.
 */

#include <Renderer/Frame/RenderProxyRegistry.hpp>

#include <Algo/Find.hpp>
#include <Algo/Sort.hpp>

/**
 * Public
 */

Lumen::FRenderProxyRegistry::FRenderProxyRegistry ( const USize InCapacity ) noexcept : Capacity( InCapacity )
{
    Entries.reserve( InCapacity );
    ScratchEntries.reserve( InCapacity );
    ScratchIndices.reserve( InCapacity );
}

/* */

Lumen::TExpected<void, Lumen::ERenderProxyError>
Lumen::FRenderProxyRegistry::Sync ( const TSpan<const FRenderMeshRecord> InMeshes,
                                    const TSpan<const FRenderTransformRecord> InTransforms,
                                    const UInt64 InSyncSequence,
                                    FRenderProxyStats &OutStats ) noexcept
{
    /**
     * INFO: Replaying the exact last accepted snapshot (same version, same spans) cannot change the result.
     */

    if ( IsReplayOfLastSync( InMeshes, InTransforms, InSyncSequence ) )
    {
        OutStats = { .Created = 0U, .Updated = static_cast<UInt32>( Entries.size() ), .Removed = 0U, .Rejected = LastRejected };
        return {};
    }

    /**
     * INFO: Stages valid meshes, sorts staged indices, and computes diff stats.
     */

    FRenderProxyStats Stats;
    Stats.Rejected = StageValidMeshes( InMeshes, InTransforms, InSyncSequence );
    SortStagedIndices();

    /**
     * INFO: Deduped count determines if capacity is exceeded, and diff stats are computed.
     */

    const USize DedupedCount = CountUniqueStaged();
    if ( DedupedCount > Capacity )
    {
        return MakeUnexpected<ERenderProxyError>( ERenderProxyError::CapacityExceeded );
    }

    /**
     * INFO: Diff stats are computed and committed, and last sync is remembered.
     */

    ComputeDiffStats( Stats );
    CommitStagedEntries( DedupedCount );
    RememberLastSync( InMeshes, InTransforms, InSyncSequence, Stats.Rejected );

    OutStats = Stats;
    return {};
}

/* */

Lumen::Bool Lumen::FRenderProxyRegistry::IsReplayOfLastSync ( const TSpan<const FRenderMeshRecord> InMeshes,
                                                              const TSpan<const FRenderTransformRecord> InTransforms,
                                                              const UInt64 InSyncSequence ) const noexcept
{
    return bHasLastSync and InSyncSequence == LastSyncSequence and InMeshes.data() == LastMeshesData and
           InMeshes.size() == LastMeshesSize and InTransforms.data() == LastTransformsData and
           InTransforms.size() == LastTransformsSize;
}

/* */

Lumen::UInt32 Lumen::FRenderProxyRegistry::StageValidMeshes ( const TSpan<const FRenderMeshRecord> InMeshes,
                                                              const TSpan<const FRenderTransformRecord> InTransforms,
                                                              const UInt64 InSyncSequence ) noexcept
{
    ScratchEntries.clear();
    ScratchIndices.clear();

    /**
     * INFO: For each mesh
     */

    UInt32 RejectedCount = 0U;
    for ( const FRenderMeshRecord &Mesh : InMeshes )
    {

        /**
         * INFO: Skip if mesh proxy ID or mesh asset ID is invalid, or transform index is out of bounds.
         */

        if ( not Mesh.ProxyId.IsValid() or not Mesh.MeshAssetId.IsValid() or Mesh.TransformIndex >= InTransforms.size() )
        {
            ++RejectedCount;
            continue;
        }

        /**
         * INFO: Skip if transform proxy ID does not match mesh proxy ID.
         */

        if ( InTransforms.at( Mesh.TransformIndex ).ProxyId != Mesh.ProxyId )
        {
            ++RejectedCount;
            continue;
        }

        /**
         * INFO: Add mesh proxy entry to scratch entries and record its index in scratch indices.
         */

        ScratchIndices.push_back( ScratchEntries.size() );
        ScratchEntries.push_back( FRenderProxyEntry{
            .ProxyId          = Mesh.ProxyId,
            .MeshAssetId      = Mesh.MeshAssetId,
            .MaterialAssetId  = Mesh.MaterialAssetId,
            .TransformIndex   = Mesh.TransformIndex,
            .Flags            = Mesh.Flags,
            .LastSyncSequence = InSyncSequence,
        } );
    }
    return RejectedCount;
}

/* */

void Lumen::FRenderProxyRegistry::SortStagedIndices () noexcept
{
    /**
     * INFO: Sorting positions with snapshot order as tiebreak keeps the first duplicate, in O(n log n).
     */

    Algo::Sort( ScratchIndices, [this] ( const USize &InLeft, const USize &InRight ) noexcept -> Bool
    {
        const FRenderProxyId LeftId  = ScratchEntries.at( InLeft ).ProxyId;
        const FRenderProxyId RightId = ScratchEntries.at( InRight ).ProxyId;

        return LeftId != RightId ? LeftId < RightId : InLeft < InRight;
    } );
}

/* */

Lumen::USize Lumen::FRenderProxyRegistry::CountUniqueStaged () const noexcept
{
    USize DedupedCount = 0ULL;
    FRenderProxyId PreviousId{};
    Bool bHasPrevious = false;

    /**
     * INFO: For each ScratchIndex
     */

    for ( const USize Index : ScratchIndices )
    {

        const FRenderProxyId Id = ScratchEntries.at( Index ).ProxyId;

        /**
         * INFO: Count the number of unique entries.
         */

        if ( not bHasPrevious or Id != PreviousId )
        {
            ++DedupedCount;
            PreviousId   = Id;
            bHasPrevious = true;
        }
    }

    return DedupedCount;
}

/* */

void Lumen::FRenderProxyRegistry::ComputeDiffStats ( FRenderProxyStats &InOutStats ) const noexcept
{
    /**
     * INFO: Both the committed entries and the deduplicated staging set are sorted, so the diff is a merge join.
     */
    const USize PreviousEntryCount = Entries.size();
    USize OldIndex                 = 0ULL;
    FRenderProxyId PreviousId{};
    Bool bHasPrevious = false;

    /**
     * INFO: For each ScratchIndex
     */

    for ( const USize Index : ScratchIndices )
    {
        const FRenderProxyId Id = ScratchEntries.at( Index ).ProxyId;

        /**
         * INFO: Skip if it is a duplicate
         */

        if ( bHasPrevious and Id == PreviousId )
        {
            continue;
        }

        PreviousId   = Id;
        bHasPrevious = true;

        /**
         * INFO: Find the position in the committed entries where this ID should be inserted.
         */

        while ( OldIndex < Entries.size() and Entries.at( OldIndex ).ProxyId < Id )
        {
            ++OldIndex;
        }

        /**
         * INFO: Insert the ID at the found position, or append it if it is new.
         */

        if ( OldIndex < Entries.size() and Entries.at( OldIndex ).ProxyId == Id )
        {
            ++InOutStats.Updated;
            ++OldIndex;
        }
        else
        {
            ++InOutStats.Created;
        }
    }
    InOutStats.Removed = static_cast<UInt32>( PreviousEntryCount - static_cast<USize>( InOutStats.Updated ) );
}

/* */

void Lumen::FRenderProxyRegistry::CommitStagedEntries ( const USize InDedupedCount ) noexcept
{
    Entries.resize( InDedupedCount );
    USize WriteIndex = 0ULL;
    FRenderProxyId PreviousId{};
    Bool bHasPrevious = false;

    /**
     * INFO: For each staged entry
     */

    for ( const USize Index : ScratchIndices )
    {
        const FRenderProxyEntry &Staged = ScratchEntries.at( Index );

        /**
         * INFO: If the staged entry is a duplicate, skip it.
         */

        if ( bHasPrevious and Staged.ProxyId == PreviousId )
        {
            continue;
        }

        /**
         * INFO: Otherwise, insert the staged entry into the entries list.
         */

        PreviousId               = Staged.ProxyId;
        bHasPrevious             = true;
        Entries.at( WriteIndex ) = Staged;
        ++WriteIndex;
    }
}

/* */

void Lumen::FRenderProxyRegistry::RememberLastSync ( const TSpan<const FRenderMeshRecord> InMeshes,
                                                     const TSpan<const FRenderTransformRecord> InTransforms,
                                                     const UInt64 InSyncSequence,
                                                     const UInt32 InRejected ) noexcept
{
    LastMeshesData     = InMeshes.data();
    LastMeshesSize     = InMeshes.size();
    LastTransformsData = InTransforms.data();
    LastTransformsSize = InTransforms.size();
    LastSyncSequence   = InSyncSequence;
    LastRejected       = InRejected;
    bHasLastSync       = true;
}

/* */

Lumen::TOptional<const Lumen::FRenderProxyEntry *> Lumen::FRenderProxyRegistry::Find ( const FRenderProxyId InId ) const noexcept
{
    const USize Index =
        static_cast<USize>( Algo::LowerBound( Entries, InId, {}, &FRenderProxyEntry::ProxyId ) - Entries.begin() );
    if ( Index >= Entries.size() or Entries.at( Index ).ProxyId != InId )
    {
        return {};
    }
    return TOptional<const FRenderProxyEntry *>( &Entries.at( Index ) );
}

/* */

Lumen::TSpan<const Lumen::FRenderProxyEntry> Lumen::FRenderProxyRegistry::GetEntries () const noexcept
{
    return { Entries.data(), Entries.size() };
}

/* */

Lumen::USize Lumen::FRenderProxyRegistry::GetSize () const noexcept
{
    return Entries.size();
}

/* */

Lumen::USize Lumen::FRenderProxyRegistry::GetCapacity () const noexcept
{
    return Capacity;
}

/* */

void Lumen::FRenderProxyRegistry::Clear () noexcept
{
    Entries.clear();
    bHasLastSync = false;
}

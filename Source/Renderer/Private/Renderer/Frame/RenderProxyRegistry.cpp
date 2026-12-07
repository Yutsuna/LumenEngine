/**
 * @file RenderProxyRegistry.cpp
 * @brief Implements capacity-bounded, deterministic proxy snapshot synchronization.
 */

#include <Renderer/Frame/RenderProxyRegistry.hpp>

#include <Algo/Sort.hpp>

namespace
{

/** @return Index of the first entry whose id is not less than InId. */
[[nodiscard]] Lumen::USize LowerBound ( const Lumen::TVector<Lumen::FRenderProxyEntry> &InEntries,
                                        const Lumen::FRenderProxyId InId ) noexcept
{
    Lumen::USize First = 0ULL;
    Lumen::USize Count = InEntries.size();
    while ( First < Count )
    {
        const Lumen::USize Middle = First + ( ( Count - First ) / 2ULL );
        if ( InEntries[Middle].ProxyId < InId )
        {
            First = Middle + 1ULL;
        }
        else
        {
            Count = Middle;
        }
    }
    return First;
}

} // namespace

Lumen::FRenderProxyRegistry::FRenderProxyRegistry ( const USize InCapacity ) noexcept : Capacity( InCapacity )
{
    Entries.reserve( InCapacity );
    ScratchEntries.reserve( InCapacity );
    ScratchIndices.reserve( InCapacity );
}

Lumen::TExpected<void, Lumen::ERenderProxyError>
Lumen::FRenderProxyRegistry::Sync ( const TSpan<const FRenderMeshRecord> InMeshes,
                                    const TSpan<const FRenderTransformRecord> InTransforms,
                                    const UInt64 InSyncSequence,
                                    FRenderProxyStats &OutStats ) noexcept
{
    /** INFO: Replaying the exact last accepted snapshot (same version, same spans) cannot change the result. */
    if ( bHasLastSync and InSyncSequence == LastSyncSequence and InMeshes.data() == LastMeshesData and
         InMeshes.size() == LastMeshesSize and InTransforms.data() == LastTransformsData and
         InTransforms.size() == LastTransformsSize )
    {
        OutStats = FRenderProxyStats{
            .Created = 0U, .Updated = static_cast<UInt32>( Entries.size() ), .Removed = 0U, .Rejected = LastRejected };
        return {};
    }

    ScratchEntries.clear();
    ScratchIndices.clear();

    FRenderProxyStats Stats;
    for ( const FRenderMeshRecord &Mesh : InMeshes )
    {
        if ( not Mesh.ProxyId.IsValid() or not Mesh.MeshAssetId.IsValid() or Mesh.TransformIndex >= InTransforms.size() )
        {
            ++Stats.Rejected;
            continue;
        }
        if ( InTransforms[Mesh.TransformIndex].ProxyId != Mesh.ProxyId )
        {
            ++Stats.Rejected;
            continue;
        }

        ScratchIndices.push_back( ScratchEntries.size() );
        ScratchEntries.push_back( FRenderProxyEntry{ .ProxyId          = Mesh.ProxyId,
                                                     .MeshAssetId      = Mesh.MeshAssetId,
                                                     .MaterialAssetId  = Mesh.MaterialAssetId,
                                                     .TransformIndex   = Mesh.TransformIndex,
                                                     .Flags            = Mesh.Flags,
                                                     .LastSyncSequence = InSyncSequence } );
    }

    /** INFO: Sorting positions with snapshot order as tiebreak keeps the first duplicate, in O(n log n). */
    Algo::Sort( ScratchIndices, [this] ( const USize &InLeft, const USize &InRight ) noexcept -> Bool
    {
        const FRenderProxyId LeftId  = ScratchEntries[InLeft].ProxyId;
        const FRenderProxyId RightId = ScratchEntries[InRight].ProxyId;
        return LeftId != RightId ? LeftId < RightId : InLeft < InRight;
    } );

    USize DedupedCount = 0ULL;
    FRenderProxyId PreviousId{};
    Bool bHasPrevious = false;
    for ( const USize Index : ScratchIndices )
    {
        const FRenderProxyId Id = ScratchEntries[Index].ProxyId;
        if ( not bHasPrevious or Id != PreviousId )
        {
            ++DedupedCount;
            PreviousId   = Id;
            bHasPrevious = true;
        }
    }
    if ( DedupedCount > Capacity )
    {
        return TUnexpected<ERenderProxyError>( ERenderProxyError::CapacityExceeded );
    }

    /** INFO: Both the committed entries and the deduplicated staging set are sorted, so the diff is a merge join. */
    const USize PreviousEntryCount = Entries.size();
    USize OldIndex                 = 0ULL;
    PreviousId                     = FRenderProxyId{};
    bHasPrevious                   = false;
    for ( const USize Index : ScratchIndices )
    {
        const FRenderProxyId Id = ScratchEntries[Index].ProxyId;
        if ( bHasPrevious and Id == PreviousId )
        {
            continue;
        }
        PreviousId   = Id;
        bHasPrevious = true;
        while ( OldIndex < Entries.size() and Entries[OldIndex].ProxyId < Id )
        {
            ++OldIndex;
        }
        if ( OldIndex < Entries.size() and Entries[OldIndex].ProxyId == Id )
        {
            ++Stats.Updated;
            ++OldIndex;
        }
        else
        {
            ++Stats.Created;
        }
    }
    Stats.Removed = static_cast<UInt32>( PreviousEntryCount - static_cast<USize>( Stats.Updated ) );

    Entries.resize( DedupedCount );
    USize WriteIndex = 0ULL;
    PreviousId       = FRenderProxyId{};
    bHasPrevious     = false;
    for ( const USize Index : ScratchIndices )
    {
        const FRenderProxyEntry &Staged = ScratchEntries[Index];
        if ( bHasPrevious and Staged.ProxyId == PreviousId )
        {
            continue;
        }
        PreviousId          = Staged.ProxyId;
        bHasPrevious        = true;
        Entries[WriteIndex] = Staged;
        ++WriteIndex;
    }

    LastMeshesData     = InMeshes.data();
    LastMeshesSize     = InMeshes.size();
    LastTransformsData = InTransforms.data();
    LastTransformsSize = InTransforms.size();
    LastSyncSequence   = InSyncSequence;
    LastRejected       = Stats.Rejected;
    bHasLastSync       = true;

    OutStats = Stats;
    return {};
}

Lumen::TOptional<const Lumen::FRenderProxyEntry *> Lumen::FRenderProxyRegistry::Find ( const FRenderProxyId InId ) const noexcept
{
    const USize Index = LowerBound( Entries, InId );
    if ( Index >= Entries.size() or Entries[Index].ProxyId != InId )
    {
        return {};
    }
    return TOptional<const FRenderProxyEntry *>( &Entries[Index] );
}

Lumen::TSpan<const Lumen::FRenderProxyEntry> Lumen::FRenderProxyRegistry::GetEntries () const noexcept
{
    return TSpan<const FRenderProxyEntry>( Entries.data(), Entries.size() );
}

Lumen::USize Lumen::FRenderProxyRegistry::GetSize () const noexcept
{
    return Entries.size();
}

Lumen::USize Lumen::FRenderProxyRegistry::GetCapacity () const noexcept
{
    return Capacity;
}

void Lumen::FRenderProxyRegistry::Clear () noexcept
{
    Entries.clear();
    bHasLastSync = false;
}

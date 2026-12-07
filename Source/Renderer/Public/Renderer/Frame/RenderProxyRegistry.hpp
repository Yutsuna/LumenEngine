/**
 * @file RenderProxyRegistry.hpp
 * @brief Capacity-bounded, allocation-free registry of canonical mesh proxies.
 */

#pragma once

#include <RendererExport.hpp>

#include <Renderer/Frame/RenderProxyTypes.hpp>

#include <Memory/Span.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

/**
 * @class FRenderProxyRegistry
 * @brief Stores one sorted entry per valid mesh proxy in the latest snapshot.
 */
class RENDERER_EXPORT FRenderProxyRegistry final
{
public:

    /** @brief Reserves storage for InCapacity proxies; zero is a valid capacity. */
    explicit FRenderProxyRegistry ( USize InCapacity ) noexcept;

public:

    FRenderProxyRegistry ( const FRenderProxyRegistry & )           = delete;
    FRenderProxyRegistry &operator=( const FRenderProxyRegistry & ) = delete;
    FRenderProxyRegistry ( FRenderProxyRegistry && )                = default;
    FRenderProxyRegistry &operator=( FRenderProxyRegistry && )      = default;
    ~FRenderProxyRegistry ()                                        = default;

public:

    /**
     * @brief Replaces the registry contents with the valid proxies of one snapshot.
     * @param InMeshes Mesh records, in any order.
     * @param InTransforms Transform records indexed by FRenderMeshRecord::TransformIndex.
     * @param InSyncSequence Sequence stamped onto every surviving proxy.
     * @param OutStats Receives the counters only when the snapshot is accepted.
     * @return CapacityExceeded when more distinct valid proxies than Capacity are
     *         present; in that case entries and stats are left untouched.
     */
    [[nodiscard]] TExpected<void, ERenderProxyError> Sync ( TSpan<const FRenderMeshRecord> InMeshes,
                                                            TSpan<const FRenderTransformRecord> InTransforms,
                                                            UInt64 InSyncSequence,
                                                            FRenderProxyStats &OutStats ) noexcept;

    /** @return A pointer to the matching entry, or empty when no proxy matches. */
    [[nodiscard]] TOptional<const FRenderProxyEntry *> Find ( FRenderProxyId InId ) const noexcept;

    /** @return The committed entries in ascending ProxyId order. */
    [[nodiscard]] TSpan<const FRenderProxyEntry> GetEntries () const noexcept;

    /** @return Number of committed proxies. */
    [[nodiscard]] USize GetSize () const noexcept;

    /** @return Reserved proxy capacity. */
    [[nodiscard]] USize GetCapacity () const noexcept;

    /** @brief Discards all committed proxies while retaining reserved storage. */
    void Clear () noexcept;

private:

    [[nodiscard]] Bool IsReplayOfLastSync ( TSpan<const FRenderMeshRecord> InMeshes,
                                            TSpan<const FRenderTransformRecord> InTransforms,
                                            UInt64 InSyncSequence ) const noexcept;
    [[nodiscard]] USize CountUniqueStaged () const noexcept;

    UInt32 StageValidMeshes ( TSpan<const FRenderMeshRecord> InMeshes,
                              TSpan<const FRenderTransformRecord> InTransforms,
                              UInt64 InSyncSequence ) noexcept;

    void SortStagedIndices () noexcept;
    void ComputeDiffStats ( FRenderProxyStats &InOutStats ) const noexcept;
    void CommitStagedEntries ( USize InDedupedCount ) noexcept;
    void RememberLastSync ( TSpan<const FRenderMeshRecord> InMeshes,
                            TSpan<const FRenderTransformRecord> InTransforms,
                            UInt64 InSyncSequence,
                            UInt32 InRejected ) noexcept;

private:

    TVector<FRenderProxyEntry> Entries;

    /** @brief Unsorted staging set in snapshot order, deduplicated after sorting ScratchIndices. */
    TVector<FRenderProxyEntry> ScratchEntries;

    /** @brief ScratchEntries positions sorted by proxy id, then by snapshot order so the first duplicate wins. */
    TVector<USize> ScratchIndices;

private:

    USize Capacity = 0ULL;

    /** @brief Identity of the last accepted snapshot; replaying it is a no-op (sequence is the snapshot version). */
    const FRenderMeshRecord *LastMeshesData          = nullptr;
    USize LastMeshesSize                             = 0ULL;
    const FRenderTransformRecord *LastTransformsData = nullptr;
    USize LastTransformsSize                         = 0ULL;
    UInt64 LastSyncSequence                          = 0ULL;
    UInt32 LastRejected                              = 0U;
    Bool bHasLastSync                                = false;
};

} // namespace Lumen

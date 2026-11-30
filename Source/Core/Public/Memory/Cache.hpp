/**
 * @file Cache.hpp
 * @brief Bounded, sharded, thread-safe content-addressed cache of immutable values.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <HAL/LockGuard.hpp>
#include <HAL/PlatformMutex.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/UniquePtr.hpp>
#include <Templates/Map.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

#include <future>

namespace Lumen
{

/**
 * @struct FCacheStats
 * @brief Statistics for a cache.
 */
struct FCacheStats final
{
    USize Hits       = 0U;
    USize Misses     = 0U;
    USize Insertions = 0U;
    USize Evictions  = 0U;
};

/**
 * @class TCache
 * @brief Bounded, sharded cache of immutable values with CLOCK eviction.
 */
template <typename TKey, typename TValue, Bool bTrackStats = true> class TCache final : public FNonCopyable
{
public:

    explicit TCache ( USize InMaxEntries ) noexcept;

    /** @return The cached value, or an empty optional on miss. */
    [[nodiscard]] TOptional<TSharedPtr<const TValue>> Find ( const TKey &InKey ) noexcept;

    /**
     * @brief Inserts a value (no-op if the key is already present: content-addressed => same content).
     * @return An optional holding the canonical cached value (the pre-existing one if any), empty if InValue is null.
     */
    TOptional<TSharedPtr<const TValue>> Store ( const TKey &InKey, TSharedPtr<const TValue> InValue ) noexcept;

    /**
     * @brief Returns the cached value, or builds it with InFactory.
     * Concurrent callers on the same key wait for the first one instead of running the factory again.
     * If the factory returns null, nothing is cached and waiters receive an empty optional.
     */
    template <typename TFactory>
    [[nodiscard]] TOptional<TSharedPtr<const TValue>> FindOrCreate ( const TKey &InKey, TFactory &&InFactory );

    /** @return The cumulative stats for this cache. */
    [[nodiscard]] FCacheStats GetStats () const noexcept;

    /** @return The number of entries in this cache. */
    [[nodiscard]] USize GetEntryCount () const noexcept;

    /** @brief Clears all entries from this cache. */
    void Clear () noexcept;

private:

    static constexpr USize CacheLineSize               = 64U;
    static constexpr USize MaxShardCount               = 64U;
    static constexpr USize MinEntriesPerShard          = 16U;
    static constexpr USize PreallocatedEntriesPerShard = 1024U;

private:

    using FSharedLock    = HAL::TSharedLock<HAL::FPlatformSharedMutex>;
    using FUniqueLock    = HAL::TUniqueLock<HAL::FPlatformSharedMutex>;
    using FValuePtr      = TSharedPtr<const TValue>;
    using FValueOptional = TOptional<FValuePtr>;
    using FPromise       = std::promise<FValueOptional>;
    using FFuture        = std::shared_future<FValueOptional>;

    struct FSlot final
    {
        TKey Key;
        TSharedPtr<const TValue> Value;
        UInt8 Visited = 0U;
    };

    /** Each group lives on its own cache line(s): lock word, read-mostly data, hit/miss counters. */
    struct alignas( CacheLineSize ) FShard final
    {
        alignas( CacheLineSize ) HAL::FPlatformSharedMutex Mutex;

        alignas( CacheLineSize ) TMap<TKey, UInt32> SlotIndices;
        TMap<TKey, FFuture> Pending;
        TVector<FSlot> Slots;
        UInt32 Hand      = 0U;
        USize Capacity   = 0U;
        USize Insertions = 0U;
        USize Evictions  = 0U;

        alignas( CacheLineSize ) TAtomic<USize> Hits{ 0U };
        TAtomic<USize> Misses{ 0U };
    };

    [[nodiscard]] static constexpr USize ComputeShardCount ( const USize InMaxEntries ) noexcept;

    [[nodiscard]] FShard &SelectShard ( const TKey &InKey ) const noexcept;

    /** Lookup + visited flag. Valid under the shared OR the exclusive lock. No stats. */
    [[nodiscard]] static FValueOptional Lookup ( FShard &InShard, const TKey &InKey ) noexcept;

    [[nodiscard]] static FValueOptional FindInShard ( FShard &InShard, const TKey &InKey ) noexcept;

    /** Exclusive lock required. The evicted value (if any) is handed back so the caller destroys it after unlock. */
    [[nodiscard]] static FValueOptional InsertLocked ( FShard &InShard,
                                                       const TKey &InKey,
                                                       TSharedPtr<const TValue> InValue,
                                                       TSharedPtr<const TValue> &OutEvicted ) noexcept;

    /** Exclusive lock required. Slot array must be full. */
    [[nodiscard]] static UInt32 SelectVictim ( FShard &InShard ) noexcept;

    const USize MaxEntries;
    const USize ShardCount;
    const USize ShardMask;
    TUniquePtr<FShard[]> Shards;
};

} // namespace Lumen

#include "Inline/Cache.inl"

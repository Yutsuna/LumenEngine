/**
 * @file Cache.inl
 * @brief Inline implementation of the bounded, sharded content-addressed cache.
 */

#pragma once

#include <Memory/Cache.hpp>
#include <Templates/Hash.hpp>

#include <algorithm>

/**
 * Private
 */

template <typename TKey, typename TValue, Lumen::Bool bTrackStats>
constexpr Lumen::USize Lumen::TCache<TKey, TValue, bTrackStats>::ComputeShardCount ( const USize InMaxEntries ) noexcept
{
    const USize Wanted = std::max<USize>( InMaxEntries / MinEntriesPerShard, 1U );
    return std::min<USize>( std::bit_floor( Wanted ), MaxShardCount );
}

/**
 * Public
 */

template <typename TKey, typename TValue, Lumen::Bool bTrackStats>
Lumen::TCache<TKey, TValue, bTrackStats>::TCache ( const USize InMaxEntries ) noexcept
    : MaxEntries( std::clamp<USize>( InMaxEntries, 1U, std::numeric_limits<UInt32>::max() ) ),
      ShardCount( ComputeShardCount( MaxEntries ) ), ShardMask( ShardCount - 1U ),
      Shards( MakeUnique<FShard[]>( ShardCount ) )
{
    /** INFO: The global bound is exact: the remainder is spread over the first shards. */
    const USize BaseCapacity = MaxEntries / ShardCount;
    const USize Remainder    = MaxEntries % ShardCount;

    for ( USize Index = 0U; Index < ShardCount; ++Index )
    {
        FShard &Shard  = Shards[Index];
        Shard.Capacity = BaseCapacity + ( Index < Remainder ? 1U : 0U );

        /** INFO: Avoid reallocation / rehash for the common sizes. */
        const USize Reserved = std::min( Shard.Capacity, PreallocatedEntriesPerShard );
        Shard.Slots.reserve( Reserved );
        Shard.SlotIndices.reserve( Reserved );
    }
}

template <typename TKey, typename TValue, Lumen::Bool bTrackStats>
Lumen::TSharedPtr<const TValue> Lumen::TCache<TKey, TValue, bTrackStats>::Find ( const TKey &InKey ) noexcept
{
    return FindInShard( SelectShard( InKey ), InKey );
}

template <typename TKey, typename TValue, Lumen::Bool bTrackStats>
Lumen::TSharedPtr<const TValue> Lumen::TCache<TKey, TValue, bTrackStats>::Store ( const TKey &InKey,
                                                                                  TSharedPtr<const TValue> InValue ) noexcept
{
    if ( not InValue ) [[unlikely]]
    {
        return {};
    }

    FShard &Shard = SelectShard( InKey );

    /** NOTE: Declare Evicted BEFORE the lock scope: destroyed AFTER unlock */
    TSharedPtr<const TValue> Evicted;
    TSharedPtr<const TValue> Result;
    {
        const FUniqueLock Lock( Shard.Mutex );
        Result = InsertLocked( Shard, InKey, std::move( InValue ), Evicted );
    }

    return Result;
}

template <typename TKey, typename TValue, Lumen::Bool bTrackStats>
template <typename TFactory>
Lumen::TSharedPtr<const TValue> Lumen::TCache<TKey, TValue, bTrackStats>::FindOrCreate ( const TKey &InKey, TFactory &&InFactory )
{
    static_assert(
        std::is_invocable_r_v<TSharedPtr<const TValue>, TFactory>,
        "TCache::FindOrCreate: the factory must be callable without arguments and return a shared pointer to the value." );

    FShard &Shard = SelectShard( InKey );

    /** INFO: Fast path: shared lock only. */
    if ( TSharedPtr<const TValue> Hit = FindInShard( Shard, InKey ) )
    {
        return Hit;
    }

    /** INFO: Slow path: become the creator, or wait for the creator already running. */
    std::promise<TSharedPtr<const TValue>> Promise;
    FFuture Waiting;
    {
        const FUniqueLock Lock( Shard.Mutex );

        /** INFO: Another thread may have finished between our shared miss and this lock. */
        if ( TSharedPtr<const TValue> Hit = Lookup( Shard, InKey ) )
        {
            return Hit;
        }

        /** INFO: Another thread may have finished between our shared miss and this lock. */
        if ( TSharedPtr<const TValue> Hit = Lookup( Shard, InKey ) )
        {
            return Hit;
        }

        const auto Pending = Shard.Pending.find( InKey );
        if ( Pending != Shard.Pending.end() )
        {
            Waiting = Pending->second;
        }
        else
        {
            Shard.Pending.emplace( InKey, Promise.get_future().share() );
        }
    }

    if ( Waiting.valid() )
    {
        return Waiting.get(); /**< Blocks without any lock held */
    }

    /**
     * @struct FCacheFlight
     * @brief Represents a flight of a value through the cache.
     */
    struct FCacheFlight final
    {
        TCache &Owner;
        FShard &Shard;
        const TKey &Key;
        std::promise<TSharedPtr<const TValue>> &Promise;
        Bool bDone = false;

        FCacheFlight ( TCache &InOwner,
                  FShard &InShard,
                  const TKey &InKey,
                  std::promise<TSharedPtr<const TValue>> &InPromise ) noexcept
            : Owner( InOwner ), Shard( InShard ), Key( InKey ), Promise( InPromise )
        {
            /* */
        }

        TSharedPtr<const TValue> Finish ( TSharedPtr<const TValue> InValue ) noexcept
        {
            bDone = true;

            TSharedPtr<const TValue> Evicted; /**< Destroyed last, after unlock and after waiters are released */
            TSharedPtr<const TValue> Canonical;
            {
                const FUniqueLock Lock( Shard.Mutex );
                if ( InValue )
                {
                    Canonical = InsertLocked( Shard, Key, std::move( InValue ), Evicted );
                }
                Shard.Pending.erase( Key );
            }
            Promise.set_value( Canonical );
            return Canonical;
        }

        ~FCacheFlight ()
        {
            if ( not bDone )
            {
                Finish( nullptr );
            }
        }
    };

    FCacheFlight Flight( *this, Shard, InKey, Promise );
    return Flight.Finish( std::invoke( std::forward<TFactory>( InFactory ) ) );
}

template <typename TKey, typename TValue, Lumen::Bool bTrackStats>
Lumen::FCacheStats Lumen::TCache<TKey, TValue, bTrackStats>::GetStats () const noexcept
{
    FCacheStats Result;
    for ( USize Index = 0U; Index < ShardCount; ++Index )
    {
        FShard &Shard = Shards[Index];
        const FSharedLock Lock( Shard.Mutex );
        Result.Insertions += Shard.Insertions;
        Result.Evictions += Shard.Evictions;
        Result.Hits += Shard.Hits.load( std::memory_order_relaxed );
        Result.Misses += Shard.Misses.load( std::memory_order_relaxed );
    }
    return Result;
}

template <typename TKey, typename TValue, Lumen::Bool bTrackStats>
Lumen::USize Lumen::TCache<TKey, TValue, bTrackStats>::GetEntryCount () const noexcept
{
    USize Count = 0U;
    for ( USize Index = 0U; Index < ShardCount; ++Index )
    {
        FShard &Shard = Shards[Index];
        const FSharedLock Lock( Shard.Mutex );
        Count += Shard.Slots.size();
    }
    return Count;
}

template <typename TKey, typename TValue, Lumen::Bool bTrackStats> void Lumen::TCache<TKey, TValue, bTrackStats>::Clear () noexcept
{
    for ( USize Index = 0U; Index < ShardCount; ++Index )
    {
        FShard &Shard = Shards[Index];

        /** INFO: Moved out under the lock, destroyed after it. */
        TVector<FSlot> OldSlots;
        TMap<TKey, UInt32> OldIndices;
        {
            const FUniqueLock Lock( Shard.Mutex );

            OldSlots.swap( Shard.Slots );
            OldIndices.swap( Shard.SlotIndices );

            const USize Reserved = std::min( Shard.Capacity, PreallocatedEntriesPerShard );
            Shard.Slots.reserve( Reserved );
            Shard.SlotIndices.reserve( Reserved );

            Shard.Hand       = 0U;
            Shard.Insertions = 0U;
            Shard.Evictions  = 0U;
            Shard.Hits.store( 0U, std::memory_order_relaxed );
            Shard.Misses.store( 0U, std::memory_order_relaxed );
        }
    }
}

/**
 * Private
 */

template <typename TKey, typename TValue, Lumen::Bool bTrackStats>
auto Lumen::TCache<TKey, TValue, bTrackStats>::SelectShard ( const TKey &InKey ) const noexcept -> FShard &
{
    const UInt64 Hash = FHash::Mix64( static_cast<UInt64>( std::hash<TKey>{}( InKey ) ) );

    return Shards[static_cast<USize>( Hash ) & ShardMask];
}

template <typename TKey, typename TValue, Lumen::Bool bTrackStats>
Lumen::TSharedPtr<const TValue> Lumen::TCache<TKey, TValue, bTrackStats>::Lookup ( FShard &InShard, const TKey &InKey ) noexcept
{
    const auto Iterator = InShard.SlotIndices.find( InKey );
    if ( Iterator == InShard.SlotIndices.end() )
    {
        return {};
    }

    FSlot &Slot = InShard.Slots[Iterator->second];

    /**
     * INFO: Relaxed + "load before store"
     *       hot entries stop dirtying the cache line once the flag is set.
     */
    std::atomic_ref<std::uint8_t> Visited( Slot.Visited );
    if ( Visited.load( std::memory_order_relaxed ) == 0U )
    {
        Visited.store( 1U, std::memory_order_relaxed );
    }
    return Slot.Value; /**< Copied under the lock: the slot may be recycled right after unlock */
}

template <typename TKey, typename TValue, Lumen::Bool bTrackStats>
Lumen::TSharedPtr<const TValue> Lumen::TCache<TKey, TValue, bTrackStats>::FindInShard ( FShard &InShard,
                                                                                        const TKey &InKey ) noexcept
{
    TSharedPtr<const TValue> Result;
    {
        const FSharedLock Lock( InShard.Mutex );
        Result = Lookup( InShard, InKey );
    }

    if constexpr ( bTrackStats )
    {
        /** INFO: Outside the critical section, relaxed, on a cache line separate from the lock and the data. */
        ( Result ? InShard.Hits : InShard.Misses ).fetch_add( 1U, std::memory_order_relaxed );
    }

    return Result;
}

template <typename TKey, typename TValue, Lumen::Bool bTrackStats>
Lumen::TSharedPtr<const TValue> Lumen::TCache<TKey, TValue, bTrackStats>::InsertLocked (
    FShard &InShard, const TKey &InKey, TSharedPtr<const TValue> InValue, TSharedPtr<const TValue> &OutEvicted ) noexcept
{
    /** INFO: Content-addressed: same key => same content. Keep the existing value (deduplicates pointers). */
    if ( const auto Iterator = InShard.SlotIndices.find( InKey ); Iterator != InShard.SlotIndices.end() )
    {
        FSlot &Existing  = InShard.Slots[Iterator->second];
        Existing.Visited = 1U; /**< Exclusive lock: no concurrent atomic_ref access */
        return Existing.Value;
    }

    UInt32 SlotIndex = 0U;

    if ( InShard.Slots.size() < InShard.Capacity )
    {
        SlotIndex = static_cast<UInt32>( InShard.Slots.size() );
        InShard.Slots.push_back( FSlot{ InKey, InValue, 0U } );
    }
    else
    {
        SlotIndex = SelectVictim( InShard );

        FSlot &Victim = InShard.Slots[SlotIndex];
        InShard.SlotIndices.erase( Victim.Key );
        OutEvicted     = std::move( Victim.Value );
        Victim.Key     = InKey;
        Victim.Value   = InValue;
        Victim.Visited = 0U;
        ++InShard.Evictions;
    }

    InShard.SlotIndices.emplace( InKey, SlotIndex );
    ++InShard.Insertions;
    return InValue;
}

template <typename TKey, typename TValue, Lumen::Bool bTrackStats>
Lumen::UInt32 Lumen::TCache<TKey, TValue, bTrackStats>::SelectVictim ( FShard &InShard ) noexcept
{
    /** INFO: Terminates in at most Slots.size() + 1 steps: every visited slot is cleared when the hand passes. */
    const UInt32 Size = static_cast<UInt32>( InShard.Slots.size() );

    for ( ;; )
    {
        const UInt32 Current = InShard.Hand;
        InShard.Hand                = ( Current + 1U == Size ) ? 0U : Current + 1U;

        const FSlot &Slot = InShard.Slots[Current];
        if ( Slot.Visited == 0U )
        {
            return Current;
        }
        Slot.Visited = 0U; /**< Second chance */
    }

}

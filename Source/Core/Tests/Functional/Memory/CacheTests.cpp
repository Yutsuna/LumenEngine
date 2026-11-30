/**
 * @file CacheTests.cpp
 * @brief Contract tests for the bounded content-addressed cache.
 */

#include <Memory/Cache.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    LUMEN_TEST( TCache, FindMissAndHit )
    {
        TCache<UInt32, UInt32> Cache( 2U );
        LUMEN_CHECK_FALSE( Cache.Find( 1U ).HasValue() );

        Cache.Store( 1U, MakeShared<UInt32>( 11U ) );
        const TOptional<TSharedPtr<const UInt32>> Found = Cache.Find( 1U );
        LUMEN_CHECK_TRUE( Found.HasValue() );
        LUMEN_CHECK_EQ( **Found, 11U );

        const FCacheStats Stats = Cache.GetStats();
        LUMEN_CHECK_EQ( Stats.Hits, 1U );
        LUMEN_CHECK_EQ( Stats.Misses, 1U );
    }

    LUMEN_TEST( TCache, EvictsOldestEntry )
    {
        TCache<UInt32, UInt32> Cache( 2U );
        Cache.Store( 1U, MakeShared<UInt32>( 1U ) );
        Cache.Store( 2U, MakeShared<UInt32>( 2U ) );
        Cache.Store( 3U, MakeShared<UInt32>( 3U ) );

        LUMEN_CHECK_FALSE( Cache.Find( 1U ).HasValue() );
        LUMEN_CHECK_TRUE( Cache.Find( 2U ).HasValue() );
        LUMEN_CHECK_TRUE( Cache.Find( 3U ).HasValue() );
        LUMEN_CHECK_EQ( Cache.GetStats().Evictions, 1U );
    }

    LUMEN_TEST( TCache, StoreReplacesValueWithoutRefreshingAge )
    {
        TCache<UInt32, UInt32> Cache( 2U );
        Cache.Store( 1U, MakeShared<UInt32>( 1U ) );
        Cache.Store( 2U, MakeShared<UInt32>( 2U ) );
        Cache.Store( 1U, MakeShared<UInt32>( 9U ) );
        Cache.Store( 3U, MakeShared<UInt32>( 3U ) );

        // FIFO: replacing a value does not make it younger, so key 1 is the first evicted.
        LUMEN_CHECK_FALSE( Cache.Find( 1U ).HasValue() );
        LUMEN_CHECK_TRUE( Cache.Find( 2U ).HasValue() );
        LUMEN_CHECK_TRUE( Cache.Find( 3U ).HasValue() );
    }

    LUMEN_TEST( TCache, ClearResetsEntriesAndStats )
    {
        TCache<UInt32, UInt32> Cache( 0U );
        Cache.Store( 1U, MakeShared<UInt32>( 1U ) );
        Cache.Store( 2U, MakeShared<UInt32>( 2U ) );
        LUMEN_CHECK_EQ( Cache.GetEntryCount(), 1U );

        Cache.Clear();
        LUMEN_CHECK_EQ( Cache.GetEntryCount(), 0U );
        LUMEN_CHECK_EQ( Cache.GetStats().Hits, 0U );
    }

} // namespace

} // namespace Lumen

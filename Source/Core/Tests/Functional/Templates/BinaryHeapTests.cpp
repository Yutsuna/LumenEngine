/**
 * @file BinaryHeapTests.cpp
 * @brief Unit tests for TBinaryHeap priority ordering.
 */

#include <String/String.hpp>
#include <Templates/BinaryHeap.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

#include <algorithm>
#include <functional>
#include <utility>

namespace Lumen
{

namespace
{

    struct FRecord final
    {
        Int32 Key     = 0;
        Int32 Payload = 0;
    };

    LUMEN_TEST( TBinaryHeap, EmptyHeapReportsNoElement )
    {
        TBinaryHeap<Int32> Heap;

        LUMEN_CHECK_TRUE( Heap.IsEmpty() );
        LUMEN_CHECK_EQ( Heap.GetSize(), 0U );
        LUMEN_CHECK_FALSE( Heap.TryTop().HasValue() );
        LUMEN_CHECK_FALSE( Heap.TryPop().HasValue() );
    }

    LUMEN_TEST( TBinaryHeap, PopsSmallestFirstByDefault )
    {
        TBinaryHeap<Int32> Heap;
        Heap.Push( 5 );
        Heap.Push( 1 );
        Heap.Push( 4 );
        Heap.Push( 1 );
        Heap.Push( 3 );

        LUMEN_CHECK_EQ( Heap.Top(), 1 );
        LUMEN_CHECK_EQ( Heap.GetSize(), 5U );

        LUMEN_CHECK_EQ( Heap.Pop(), 1 );
        LUMEN_CHECK_EQ( Heap.Pop(), 1 );
        LUMEN_CHECK_EQ( Heap.Pop(), 3 );
        LUMEN_CHECK_EQ( Heap.Pop(), 4 );
        LUMEN_CHECK_EQ( Heap.Pop(), 5 );
        LUMEN_CHECK_TRUE( Heap.IsEmpty() );
    }

    LUMEN_TEST( TBinaryHeap, PopsLargestFirstWithGreater )
    {
        TBinaryHeap<Int32, std::greater<>> Heap;
        Heap.Push( 5 );
        Heap.Push( 1 );
        Heap.Push( 4 );

        LUMEN_CHECK_EQ( Heap.Pop(), 5 );
        LUMEN_CHECK_EQ( Heap.Pop(), 4 );
        LUMEN_CHECK_EQ( Heap.Pop(), 1 );
        LUMEN_CHECK_TRUE( Heap.IsEmpty() );
    }

    LUMEN_TEST( TBinaryHeap, InterleavedPushAndPopKeepsOrder )
    {
        TBinaryHeap<UInt32> Heap;
        Heap.Push( 7U );
        Heap.Push( 3U );
        LUMEN_CHECK_EQ( Heap.Pop(), 3U );
        Heap.Push( 1U );
        Heap.Push( 9U );
        LUMEN_CHECK_EQ( Heap.Pop(), 1U );
        LUMEN_CHECK_EQ( Heap.Pop(), 7U );
        Heap.Push( 2U );
        LUMEN_CHECK_EQ( Heap.Pop(), 2U );
        LUMEN_CHECK_EQ( Heap.Pop(), 9U );
        LUMEN_CHECK_TRUE( Heap.IsEmpty() );
    }

    LUMEN_TEST( TBinaryHeap, CustomComparatorOrdersByKey )
    {
        constexpr auto ByKey = [] ( const FRecord &InLeft, const FRecord &InRight ) noexcept
        {
            return InLeft.Key < InRight.Key;
        };
        TBinaryHeap<FRecord, decltype( ByKey )> Heap( ByKey );
        Heap.Push( FRecord{ .Key = 4, .Payload = 40 } );
        Heap.Push( FRecord{ .Key = 1, .Payload = 10 } );
        Heap.Push( FRecord{ .Key = 4, .Payload = 41 } );

        const FRecord First = Heap.Pop();
        LUMEN_CHECK_EQ( First.Key, 1 );
        LUMEN_CHECK_EQ( First.Payload, 10 );
        LUMEN_CHECK_EQ( Heap.Pop().Key, 4 );
        LUMEN_CHECK_EQ( Heap.Pop().Key, 4 );
        LUMEN_CHECK_TRUE( Heap.IsEmpty() );
    }

    LUMEN_TEST( TBinaryHeap, NonTrivialValueType )
    {
        TBinaryHeap<FString> Heap;
        Heap.Push( FString( "pear" ) );
        Heap.Push( FString( "apple" ) );
        Heap.Push( FString( "kiwi" ) );

        LUMEN_CHECK_TRUE( Heap.Pop() == FString( "apple" ) );
        LUMEN_CHECK_TRUE( Heap.Pop() == FString( "kiwi" ) );
        LUMEN_CHECK_TRUE( Heap.Pop() == FString( "pear" ) );
        LUMEN_CHECK_TRUE( Heap.IsEmpty() );
    }

    LUMEN_TEST( TBinaryHeap, ClearRetainsCapacityAndAllowsReuse )
    {
        TBinaryHeap<Int32> Heap( 16U );
        LUMEN_CHECK_TRUE( Heap.GetCapacity() >= 16U );

        Heap.Push( 9 );
        Heap.Push( 2 );
        Heap.Clear();

        LUMEN_CHECK_TRUE( Heap.IsEmpty() );
        LUMEN_CHECK_EQ( Heap.GetSize(), 0U );
        LUMEN_CHECK_TRUE( Heap.GetCapacity() >= 16U );

        Heap.Push( 8 );
        Heap.Push( 6 );
        LUMEN_CHECK_EQ( Heap.Pop(), 6 );
        LUMEN_CHECK_EQ( Heap.Pop(), 8 );
    }

    LUMEN_TEST( TBinaryHeap, ReserveGrowsCapacity )
    {
        TBinaryHeap<Int32> Heap;
        Heap.Reserve( 32U );
        LUMEN_CHECK_TRUE( Heap.GetCapacity() >= 32U );
        LUMEN_CHECK_TRUE( Heap.IsEmpty() );
    }

    LUMEN_TEST( TBinaryHeap, LargeRandomInputMatchesSortedOrder )
    {
        constexpr USize ValueCount = 10000U;

        TVector<Int32> Expected;
        Expected.reserve( ValueCount );

        TBinaryHeap<Int32> Heap( ValueCount );
        UInt32 RandomState = 2654435761U;
        for ( USize Index = 0U; Index < ValueCount; ++Index )
        {
            RandomState       = ( RandomState * 1664525U ) + 1013904223U;
            const Int32 Value = static_cast<Int32>( RandomState % 1000U );
            Expected.push_back( Value );
            Heap.Push( Value );
        }
        std::sort( Expected.begin(), Expected.end() );

        for ( const Int32 Value : Expected )
        {
            const TOptional<Int32> Popped = Heap.TryPop();
            LUMEN_CHECK_TRUE( Popped.HasValue() );
            LUMEN_CHECK_EQ( *Popped, Value );
        }
        LUMEN_CHECK_TRUE( Heap.IsEmpty() );
    }

} // namespace

} // namespace Lumen

/**
 * @file AlgoFindTest.cpp
 * @brief Exhaustive functional tests for every Algo::Find* overload and the LowerBound/UpperBound bounds.
 */

#include <Algo/Find.hpp>
#include <Tests/UnitTest.hpp>

#include <Memory/Span.hpp>
#include <Memory/UniquePtr.hpp>
#include <Templates/Array.hpp>
#include <Templates/Vector.hpp>

#include <functional>
#include <list>
#include <type_traits>
#include <utility>

namespace Lumen
{

namespace
{

    /** @brief Named predicates so tests read as specs and can be used in static_asserts. */
    [[nodiscard]] Bool IsPositive ( const Int32 V ) noexcept
    {
        return V > 0;
    }
    [[nodiscard]] Bool IsEven ( const Int32 V ) noexcept
    {
        return ( V % 2 ) == 0;
    }
    [[nodiscard]] Bool AlwaysFalse ( const Int32 LUMEN_UNUSED InValue ) noexcept
    {
        return false;
    }
    [[nodiscard]] Bool AlwaysTrue ( const Int32 LUMEN_UNUSED InValue ) noexcept
    {
        return true;
    }
    [[nodiscard]] Bool LessThan ( const Int32 L, const Int32 R ) noexcept
    {
        return L < R;
    }
    [[nodiscard]] Bool SameMod3 ( const Int32 L, const Int32 R ) noexcept
    {
        return ( L % 3 ) == ( R % 3 );
    }

    /** @brief Element searched heterogeneously by its Id member in the LowerBound/UpperBound tests. */
    struct FKeyedEntry
    {
        Int32 Id;
    };

    struct FOverloadedAddress
    {
        Int32 Value;

        FOverloadedAddress *operator&() noexcept
        {
            return nullptr;
        }
    };

    [[nodiscard]] TVector<Int32> MakeRange ( const std::initializer_list<Int32> Values )
    {
        return { Values };
    }

    template <class TElement> void CheckEveryContiguousFindPosition ( const TElement InFill, const TElement InNeedle )
    {
        TVector<TElement> Values( 33U, InFill );

        for ( USize Index = 0U; Index < Values.size(); ++Index )
        {
            Values[Index] = InNeedle;

            const auto IteratorResult = Algo::Find( Values.begin(), Values.end(), InNeedle );
            LUMEN_CHECK_TRUE( IteratorResult == Values.begin() + static_cast<ISize>( Index ) );

            const auto *PointerResult = Algo::Find( Values, InNeedle );
            LUMEN_CHECK_TRUE( PointerResult == Values.data() + Index );
            Values[Index] = InFill;
        }

        LUMEN_CHECK_TRUE( Algo::Find( Values.begin(), Values.end(), InNeedle ) == Values.end() );
        LUMEN_CHECK_TRUE( Algo::Find( Values, InNeedle ) == nullptr );
    }

    /** @brief Canonical six-element sequence used by most tests. */
    [[nodiscard]] TVector<Int32> Canonical ()
    {
        return MakeRange( { 4, 8, 15, 16, 23, 42 } );
    }

    /**
     * Compile-time: every overload yields the exact expected type.
     * A refactor that changes an overload's return type fails here before runtime.
     */

    template <class TRangeType>
    concept CPointerFindRange =
        requires( TRangeType &&Range ) { Algo::FindIf( std::forward<TRangeType>( Range ), &IsPositive ); };

    static_assert( CPointerFindRange<TVector<Int32> &> );
    static_assert( CPointerFindRange<TSpan<Int32>> );
    static_assert( not CPointerFindRange<TVector<Int32>> );
    static_assert( not CPointerFindRange<TVector<Bool> &> );

    // Range overloads (return raw pointer).
    static_assert( Concepts::CIsSame<decltype( Algo::FindIf( std::declval<TVector<Int32> &>(), &IsPositive ) ), Int32 *> );
    static_assert( Concepts::CIsSame<decltype( Algo::Find( std::declval<TVector<Int32> &>(), Int32{} ) ), Int32 *> );
    static_assert( Concepts::CIsSame<decltype( Algo::FindIfNot( std::declval<TVector<Int32> &>(), &IsEven ) ), Int32 *> );

    // Range overloads on a const container (return pointer-to-const).
    static_assert(
        Concepts::CIsSame<decltype( Algo::FindIf( std::declval<const TVector<Int32> &>(), &IsPositive ) ), const Int32 *> );
    static_assert( Concepts::CIsSame<decltype( Algo::Find( std::declval<const TVector<Int32> &>(), Int32{} ) ), const Int32 *> );
    static_assert(
        Concepts::CIsSame<decltype( Algo::FindIfNot( std::declval<const TVector<Int32> &>(), &IsEven ) ), const Int32 *> );

    // Range *OrNone overloads (return a COPY, not a pointer).
    static_assert(
        Concepts::CIsSame<decltype( Algo::FindIfOrNone( std::declval<TVector<Int32> &>(), &IsPositive ) ), TOptional<Int32>> );
    static_assert(
        Concepts::CIsSame<decltype( Algo::FindOrNone( std::declval<TVector<Int32> &>(), Int32{} ) ), TOptional<Int32>> );
    static_assert(
        Concepts::CIsSame<decltype( Algo::FindIfNotOrNone( std::declval<TVector<Int32> &>(), &IsEven ) ), TOptional<Int32>> );

    // Iterator overloads (return the iterator type).
    using FIntIterator      = TVector<Int32>::iterator;
    using FIntConstIterator = TVector<Int32>::const_iterator;

    static_assert(
        Concepts::CIsSame<decltype( Algo::FindIf( std::declval<FIntIterator>(), std::declval<FIntIterator>(), &IsPositive ) ),
                          FIntIterator> );
    static_assert(
        Concepts::CIsSame<decltype( Algo::Find( std::declval<FIntIterator>(), std::declval<FIntIterator>(), Int32{} ) ),
                          FIntIterator> );
    static_assert(
        Concepts::CIsSame<decltype( Algo::FindIfNot( std::declval<FIntIterator>(), std::declval<FIntIterator>(), &IsEven ) ),
                          FIntIterator> );
    static_assert( Concepts::CIsSame<decltype( Algo::FindIfEqual(
                                         std::declval<FIntIterator>(), std::declval<FIntIterator>(), Int32{}, &SameMod3 ) ),
                                     FIntIterator> );

    static_assert( Concepts::CIsSame<
                   decltype( Algo::FindIfOrNone( std::declval<FIntIterator>(), std::declval<FIntIterator>(), &IsPositive ) ),
                   TOptional<FIntIterator>> );
    static_assert(
        Concepts::CIsSame<decltype( Algo::FindOrNone( std::declval<FIntIterator>(), std::declval<FIntIterator>(), Int32{} ) ),
                          TOptional<FIntIterator>> );
    static_assert( Concepts::CIsSame<
                   decltype( Algo::FindIfNotOrNone( std::declval<FIntIterator>(), std::declval<FIntIterator>(), &IsEven ) ),
                   TOptional<FIntIterator>> );
    static_assert( Concepts::CIsSame<decltype( Algo::FindIfEqualOrNone(
                                         std::declval<FIntIterator>(), std::declval<FIntIterator>(), Int32{}, &SameMod3 ) ),
                                     TOptional<FIntIterator>> );

    // LowerBound/UpperBound iterator overloads (return the iterator type, like Find).
    static_assert(
        Concepts::CIsSame<decltype( Algo::LowerBound( std::declval<FIntIterator>(), std::declval<FIntIterator>(), Int32{} ) ),
                          FIntIterator> );
    static_assert( Concepts::CIsSame<
                   decltype( Algo::UpperBound( std::declval<FIntConstIterator>(), std::declval<FIntConstIterator>(), Int32{} ) ),
                   FIntConstIterator> );
    static_assert( Concepts::CIsSame<
                   decltype( Algo::LowerBound( std::declval<FIntIterator>(), std::declval<FIntIterator>(), Int32{}, &LessThan ) ),
                   FIntIterator> );
    static_assert(
        Concepts::CIsSame<decltype( Algo::UpperBound( std::declval<Int32 *>(), std::declval<Int32 *>(), Int32{}, &LessThan ) ),
                          Int32 *> );

    // LowerBound/UpperBound range overloads (return an iterator, never a pointer: End must be representable).
    static_assert( Concepts::CIsSame<decltype( Algo::LowerBound( std::declval<TVector<Int32> &>(), Int32{} ) ), FIntIterator> );
    static_assert(
        Concepts::CIsSame<decltype( Algo::UpperBound( std::declval<const TVector<Int32> &>(), Int32{} ) ), FIntConstIterator> );
    static_assert( Concepts::CIsSame<decltype( Algo::LowerBound( std::declval<TSpan<Int32>>(), Int32{} ) ),
                                     decltype( Algo::Begin( std::declval<TSpan<Int32>>() ) )> );

    // Bounds require random access: a bidirectional iterator, a non-random-access range and an
    // owning (non-borrowed) range whose iterators would dangle are all rejected at compile time.
    template <class TIterator>
    concept CLowerBoundIterator = requires( TIterator It ) { Algo::LowerBound( It, It, Int32{} ); };

    template <class TRangeType>
    concept CLowerBoundRange = requires( TRangeType &&Range ) { Algo::LowerBound( std::forward<TRangeType>( Range ), Int32{} ); };

    static_assert( CLowerBoundIterator<Int32 *> );
    static_assert( CLowerBoundIterator<FIntIterator> );
    static_assert( not CLowerBoundIterator<std::list<Int32>::iterator> );
    static_assert( CLowerBoundRange<TVector<Int32> &> );
    static_assert( CLowerBoundRange<TSpan<Int32>> );
    static_assert( not CLowerBoundRange<TVector<Int32>> );
    static_assert( not CLowerBoundRange<std::list<Int32> &> );

    constexpr Int32 ConstexprFindValues[] = { 7, 7, 42, 7, 7 };
    static_assert( Algo::Find( ConstexprFindValues, ConstexprFindValues + 5, 42 ) == ConstexprFindValues + 2 );
    static_assert( Algo::Find( ConstexprFindValues, 42 ) == ConstexprFindValues + 2 );

    constexpr Int32 ConstexprSortedValues[] = { 1, 2, 2, 2, 3, 5 };
    static_assert( Algo::LowerBound( ConstexprSortedValues, ConstexprSortedValues + 6, 2 ) == ConstexprSortedValues + 1 );
    static_assert( Algo::UpperBound( ConstexprSortedValues, ConstexprSortedValues + 6, 2 ) == ConstexprSortedValues + 4 );
    static_assert( Algo::LowerBound( ConstexprSortedValues, 2 ) == ConstexprSortedValues + 1 );
    static_assert( Algo::UpperBound( ConstexprSortedValues, 9 ) == ConstexprSortedValues + 6 );
    static_assert( Algo::LowerBound( ConstexprSortedValues, 0 ) == ConstexprSortedValues );
    static_assert( Concepts::CBorrowedRange<TSpan<Int32>> );
    static_assert( Concepts::CBorrowedRange<TVector<Int32> &> );
    static_assert( not Concepts::CBorrowedRange<TVector<Int32>> );

    /**
     * Iterator-based FindIf
     */

    LUMEN_TEST( Algo_FindIf_Iter, FoundAtFirstElement )
    {
        TVector<Int32> Values = Canonical();
        const auto It         = Algo::FindIf( Values.begin(), Values.end(), [] ( const Int32 V ) noexcept
        {
            return V == 4;
        } );
        LUMEN_CHECK_TRUE( It == Values.begin() );
        LUMEN_CHECK_EQ( *It, 4 );
    }

    LUMEN_TEST( Algo_FindIf_Iter, FoundAtMiddle )
    {
        TVector<Int32> Values = Canonical();
        const auto It         = Algo::FindIf( Values.begin(), Values.end(), [] ( const Int32 V ) noexcept
        {
            return V == 15;
        } );
        LUMEN_CHECK_TRUE( It != Values.end() );
        LUMEN_CHECK_EQ( *It, 15 );
        LUMEN_CHECK_EQ( static_cast<USize>( It - Values.begin() ), 2U );
    }

    LUMEN_TEST( Algo_FindIf_Iter, FoundAtLast )
    {
        TVector<Int32> Values = Canonical();
        const auto It         = Algo::FindIf( Values.begin(), Values.end(), [] ( const Int32 V ) noexcept
        {
            return V == 42;
        } );
        LUMEN_CHECK_TRUE( It == Values.end() - 1 );
        LUMEN_CHECK_EQ( *It, 42 );
    }

    LUMEN_TEST( Algo_FindIf_Iter, NotFound )
    {
        TVector<Int32> Values = Canonical();
        const auto It         = Algo::FindIf( Values.begin(), Values.end(), [] ( const Int32 V ) noexcept
        {
            return V > 1000;
        } );
        LUMEN_CHECK_TRUE( It == Values.end() );
    }

    LUMEN_TEST( Algo_FindIf_Iter, EmptyRange )
    {
        TVector<Int32> Values;
        const auto It = Algo::FindIf( Values.begin(), Values.end(), &AlwaysTrue );
        LUMEN_CHECK_TRUE( It == Values.end() );
    }

    LUMEN_TEST( Algo_FindIf_Iter, FirstMatchWinsOnDuplicates )
    {
        TVector<Int32> Values = MakeRange( { 7, 7, 7 } );
        const auto It         = Algo::FindIf( Values.begin(), Values.end(), [] ( const Int32 V ) noexcept
        {
            return V == 7;
        } );
        LUMEN_CHECK_TRUE( It == Values.begin() );
    }

    LUMEN_TEST( Algo_FindIf_Iter, StopsAfterFirstMatch_PredicateCounted )
    {
        TVector<Int32> Values = Canonical();
        Int32 Evaluations     = 0;
        const auto It         = Algo::FindIf( Values.begin(), Values.end(), [&Evaluations] ( const Int32 V ) noexcept
        {
            ++Evaluations;
            return V == 15;
        } );
        LUMEN_CHECK_TRUE( It != Values.end() );
        LUMEN_CHECK_EQ( Evaluations, 3 );
    }

    LUMEN_TEST( Algo_FindIf_Iter, WorksOnRawPointers )
    {
        Int32 Raw[]     = { 1, 2, 3, 4, 5 };
        Int32 *End      = Raw + 5;
        const Int32 *It = Algo::FindIf( Raw, End, [] ( const Int32 V ) noexcept
        {
            return V == 4;
        } );
        LUMEN_CHECK_TRUE( It == Raw + 3 );
        LUMEN_CHECK_EQ( *It, 4 );
    }

    LUMEN_TEST( Algo_FindIf_Iter, PredicateReturningInt )
    {

        TVector<Int32> Values = Canonical();
        const auto It         = Algo::FindIf( Values.begin(), Values.end(), [] ( const Int32 V ) noexcept
        {
            return V == 16 ? 1 : 0;
        } );
        LUMEN_CHECK_TRUE( It != Values.end() );
        LUMEN_CHECK_EQ( *It, 16 );
    }

    LUMEN_TEST( Algo_FindIf_Iter, ConstRange )
    {
        const TVector<Int32> Values = Canonical();
        const auto It               = Algo::FindIf( Values.begin(), Values.end(), [] ( const Int32 V ) noexcept
        {
            return V == 23;
        } );
        LUMEN_CHECK_TRUE( It != Values.end() );
        LUMEN_CHECK_EQ( *It, 23 );
    }

    /**
     * Iterator-based Find
     */

    LUMEN_TEST( Algo_Find_Iter, Found )
    {
        TVector<Int32> Values = Canonical();
        const auto It         = Algo::Find( Values.begin(), Values.end(), 23 );
        LUMEN_CHECK_TRUE( It != Values.end() );
        LUMEN_CHECK_EQ( *It, 23 );
    }

    LUMEN_TEST( Algo_Find_Iter, NotFound )
    {
        TVector<Int32> Values = Canonical();
        const auto It         = Algo::Find( Values.begin(), Values.end(), 999 );
        LUMEN_CHECK_TRUE( It == Values.end() );
    }

    LUMEN_TEST( Algo_Find_Iter, EmptyRange )
    {
        TVector<Int32> Values;
        const auto It = Algo::Find( Values.begin(), Values.end(), 1 );
        LUMEN_CHECK_TRUE( It == Values.end() );
    }

    LUMEN_TEST( Algo_Find_Iter, ReturnsFirstOfDuplicates )
    {
        TVector<Int32> Values = MakeRange( { 3, 5, 3, 5 } );
        const auto It         = Algo::Find( Values.begin(), Values.end(), 5 );
        LUMEN_CHECK_TRUE( It == Values.begin() + 1 );
    }

    LUMEN_TEST( Algo_Find_Iter, ContiguousInt16EveryVectorLaneAndTail )
    {
        CheckEveryContiguousFindPosition<Int16>( 7, 42 );
    }

    LUMEN_TEST( Algo_Find_Iter, ContiguousInt32EveryVectorLaneAndTail )
    {
        CheckEveryContiguousFindPosition<Int32>( 7, 42 );
    }

    LUMEN_TEST( Algo_Find_Iter, ContiguousInt64EveryVectorLaneAndTail )
    {
        CheckEveryContiguousFindPosition<Int64>( 7, 42 );
    }

    LUMEN_TEST( Algo_Find_Iter, ContiguousUInt64EveryVectorLaneAndTail )
    {
        CheckEveryContiguousFindPosition<UInt64>( 7U, 42U );
    }

    LUMEN_TEST( Algo_Find_Iter, ContiguousBytesUseExactFirstMatch )
    {
        CheckEveryContiguousFindPosition<UInt8>( 7U, 42U );
        CheckEveryContiguousFindPosition<Int8>( -7, -42 );
        CheckEveryContiguousFindPosition<AnsiChar>( 'a', 'z' );
    }

    LUMEN_TEST( Algo_Find_Iter, DifferentValueTypeKeepsScalarPromotionSemantics )
    {
        const TVector<UInt8> Values{ 0U, 1U, 2U };
        LUMEN_CHECK_TRUE( Algo::Find( Values.begin(), Values.end(), 256 ) == Values.end() );
    }

    /**
     * Iterator-based FindIfNot
     */

    LUMEN_TEST( Algo_FindIfNot_Iter, FoundFirstNonEven )
    {
        TVector<Int32> Values = MakeRange( { 2, 4, 6, 7, 8 } );
        const auto It         = Algo::FindIfNot( Values.begin(), Values.end(), &IsEven );
        LUMEN_CHECK_TRUE( It == Values.begin() + 3 );
        LUMEN_CHECK_EQ( *It, 7 );
    }

    LUMEN_TEST( Algo_FindIfNot_Iter, AllMatch_ReturnsEnd )
    {
        TVector<Int32> Values = MakeRange( { 2, 4, 6 } );
        const auto It         = Algo::FindIfNot( Values.begin(), Values.end(), &IsEven );
        LUMEN_CHECK_TRUE( It == Values.end() );
    }

    LUMEN_TEST( Algo_FindIfNot_Iter, EmptyRange )
    {
        TVector<Int32> Values;
        const auto It = Algo::FindIfNot( Values.begin(), Values.end(), &IsEven );
        LUMEN_CHECK_TRUE( It == Values.end() );
    }

    /**
     * Iterator-based FindIfEqual
     */

    LUMEN_TEST( Algo_FindIfEqual_Iter, FoundByComparator )
    {
        TVector<Int32> Values = MakeRange( { 10, 20, 30, 40 } );

        const auto It = Algo::FindIfEqual( Values.begin(), Values.end(), 40, &SameMod3 );
        LUMEN_CHECK_TRUE( It == Values.begin() );
        LUMEN_CHECK_EQ( *It, 10 );
    }

    LUMEN_TEST( Algo_FindIfEqual_Iter, NotFound )
    {
        TVector<Int32> Values = MakeRange( { 10, 20, 30 } );
        const auto It         = Algo::FindIfEqual( Values.begin(), Values.end(), 0, &LessThan );
        LUMEN_CHECK_TRUE( It == Values.end() );
    }

    LUMEN_TEST( Algo_FindIfEqual_Iter, EmptyRange )
    {
        TVector<Int32> Values;
        const auto It = Algo::FindIfEqual( Values.begin(), Values.end(), 0, &SameMod3 );
        LUMEN_CHECK_TRUE( It == Values.end() );
    }

    /**
     * Iterator-based *OrNone variants
     */

    LUMEN_TEST( Algo_FindIfOrNone_Iter, Found )
    {
        TVector<Int32> Values = Canonical();
        const auto Result     = Algo::FindIfOrNone( Values.begin(), Values.end(), [] ( const Int32 V ) noexcept
        {
            return V == 16;
        } );
        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_TRUE( *Result == Values.begin() + 3 );
        LUMEN_CHECK_EQ( **Result, 16 );
    }

    LUMEN_TEST( Algo_FindIfOrNone_Iter, NotFound )
    {
        TVector<Int32> Values = Canonical();
        const auto Result     = Algo::FindIfOrNone( Values.begin(), Values.end(), &AlwaysFalse );
        LUMEN_CHECK_FALSE( Result.HasValue() );
    }

    LUMEN_TEST( Algo_FindIfOrNone_Iter, EmptyRange )
    {
        TVector<Int32> Values;
        const auto Result = Algo::FindIfOrNone( Values.begin(), Values.end(), &AlwaysTrue );
        LUMEN_CHECK_FALSE( Result.HasValue() );
    }

    LUMEN_TEST( Algo_FindOrNone_Iter, Found )
    {
        TVector<Int32> Values = Canonical();
        const auto Result     = Algo::FindOrNone( Values.begin(), Values.end(), 42 );
        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( **Result, 42 );
    }

    LUMEN_TEST( Algo_FindOrNone_Iter, NotFound )
    {
        TVector<Int32> Values = Canonical();
        const auto Result     = Algo::FindOrNone( Values.begin(), Values.end(), 999 );
        LUMEN_CHECK_FALSE( Result.HasValue() );
    }

    LUMEN_TEST( Algo_FindIfNotOrNone_Iter, Found )
    {
        TVector<Int32> Values = MakeRange( { 2, 4, 7 } );
        const auto Result     = Algo::FindIfNotOrNone( Values.begin(), Values.end(), &IsEven );
        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( **Result, 7 );
    }

    LUMEN_TEST( Algo_FindIfNotOrNone_Iter, NotFound )
    {
        TVector<Int32> Values = MakeRange( { 2, 4, 6 } );
        const auto Result     = Algo::FindIfNotOrNone( Values.begin(), Values.end(), &IsEven );
        LUMEN_CHECK_FALSE( Result.HasValue() );
    }

    LUMEN_TEST( Algo_FindIfEqualOrNone_Iter, Found )
    {
        TVector<Int32> Values = MakeRange( { 10, 20, 30 } );
        const auto Result     = Algo::FindIfEqualOrNone( Values.begin(), Values.end(), 30, &SameMod3 );
        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( **Result, 30 );
    }

    LUMEN_TEST( Algo_FindIfEqualOrNone_Iter, NotFound )
    {
        TVector<Int32> Values = MakeRange( { 10, 20, 30 } );
        const auto Result     = Algo::FindIfEqualOrNone( Values.begin(), Values.end(), 0, &LessThan );
        LUMEN_CHECK_FALSE( Result.HasValue() );
    }

    /**
     * Range-based FindIf the overload most vulnerable to the ForEachUntil refactor.
     *  - must return the EXACT address of the matching element,
     *  - must allow mutation through that pointer.
     */

    LUMEN_TEST( Algo_FindIf_Range, ReturnsExactPointerToMiddleElement )
    {
        TVector<Int32> Values = Canonical();

        const Int32 *Found = Algo::FindIf( Values, [] ( const Int32 V ) noexcept
        {
            return V == 15;
        } );

        LUMEN_CHECK_TRUE( Found != nullptr );
        LUMEN_CHECK_TRUE( Found == &Values[2] );
        LUMEN_CHECK_TRUE( Found == Values.data() + 2 );
        LUMEN_CHECK_EQ( *Found, 15 );
    }

    LUMEN_TEST( Algo_FindIf_Range, ReturnsPointerToFirstElement )
    {
        TVector<Int32> Values = Canonical();
        const Int32 *Found    = Algo::FindIf( Values, [] ( const Int32 V ) noexcept
        {
            return V == 4;
        } );
        LUMEN_CHECK_TRUE( Found == Values.data() );
    }

    LUMEN_TEST( Algo_FindIf_Range, ReturnsPointerToLastElement )
    {
        TVector<Int32> Values = Canonical();
        const Int32 *Found    = Algo::FindIf( Values, [] ( const Int32 V ) noexcept
        {
            return V == 42;
        } );
        LUMEN_CHECK_TRUE( Found == &Values.back() );
    }

    LUMEN_TEST( Algo_FindIf_Range, NotFound_ReturnsNull )
    {
        TVector<Int32> Values = Canonical();
        const Int32 *Found    = Algo::FindIf( Values, &AlwaysFalse );
        LUMEN_CHECK_TRUE( Found == nullptr );
    }

    LUMEN_TEST( Algo_FindIf_Range, EmptyRange_ReturnsNull )
    {
        TVector<Int32> Values;
        const Int32 *Found = Algo::FindIf( Values, &AlwaysTrue );
        LUMEN_CHECK_TRUE( Found == nullptr );
    }

    LUMEN_TEST( Algo_FindIf_Range, RegressionForEachUntilDoesNotLoseTheElement )
    {
        TVector<Int32> Values = Canonical();

        const Int32 *Found = Algo::FindIf( Values, [] ( const Int32 V ) noexcept
        {
            return V == 16;
        } );

        LUMEN_CHECK_MSG( Found != nullptr, "FindIf returned nullptr on a present element — ForEachUntil refactor regression" );
        LUMEN_CHECK_TRUE( Found == &Values[3] );
        LUMEN_CHECK_EQ( *Found, 16 );
    }

    LUMEN_TEST( Algo_FindIf_Range, MutationThroughPointerHitsTheContainer )
    {
        TVector<Int32> Values = Canonical();

        Int32 *Found = Algo::FindIf( Values, [] ( const Int32 V ) noexcept
        {
            return V == 23;
        } );
        LUMEN_CHECK_TRUE( Found != nullptr );
        if ( Found != nullptr )
        {
            *Found = 999;
        }

        LUMEN_CHECK_EQ( Values[4], 999 );
        LUMEN_CHECK_TRUE( Values == MakeRange( { 4, 8, 15, 16, 999, 42 } ) );
    }

    LUMEN_TEST( Algo_FindIf_Range, ConstRangeReturnsConstPointer )
    {
        const TVector<Int32> Values = Canonical();
        const Int32 *Found          = Algo::FindIf( Values, [] ( const Int32 V ) noexcept
        {
            return V == 16;
        } );
        LUMEN_CHECK_TRUE( Found == &Values[3] );
    }

    LUMEN_TEST( Algo_FindIf_Range, WorksOnFixedArray )
    {
        TArray<Int32, 5> Values{ { 9, 8, 7, 6, 5 } };
        const Int32 *Found = Algo::FindIf( Values, [] ( const Int32 V ) noexcept
        {
            return V == 7;
        } );
        LUMEN_CHECK_TRUE( Found == &Values[2] );
    }

    LUMEN_TEST( Algo_FindIf_Range, WorksOnSpan )
    {
        TVector<Int32> Storage = Canonical();
        TSpan<Int32> View( Storage.data() + 1, 3 );
        const Int32 *Found = Algo::FindIf( View, [] ( const Int32 V ) noexcept
        {
            return V == 15;
        } );
        LUMEN_CHECK_TRUE( Found == Storage.data() + 2 );
    }

    LUMEN_TEST( Algo_FindIf_Range, StopsAfterFirstMatch_PredicateCounted )
    {
        TVector<Int32> Values = Canonical();
        Int32 Evaluations     = 0;
        const Int32 *Found    = Algo::FindIf( Values, [&Evaluations] ( const Int32 V ) noexcept
        {
            ++Evaluations;
            return V == 15;
        } );
        LUMEN_CHECK_TRUE( Found == &Values[2] );
        LUMEN_CHECK_EQ( Evaluations, 3 );
    }

    LUMEN_TEST( Algo_FindIf_Range, NonTrivialValueType )
    {
        TVector<FString> Values{ FString( "alpha" ), FString( "beta" ), FString( "gamma" ) };
        const FString *Found = Algo::FindIf( Values, [] ( const FString &V )
        {
            return V == "beta";
        } );
        LUMEN_CHECK_TRUE( Found == &Values[1] );
    }

    /**
     * Range-based Find
     */

    LUMEN_TEST( Algo_Find_Range, Found_ReturnsExactPointer )
    {
        TVector<Int32> Values = Canonical();
        const Int32 *Found    = Algo::Find( Values, 16 );
        LUMEN_CHECK_TRUE( Found == &Values[3] );
    }

    LUMEN_TEST( Algo_Find_Range, ReturnsFirstOfDuplicates )
    {
        TVector<Int32> Values = MakeRange( { 3, 5, 3, 5 } );
        const Int32 *Found    = Algo::Find( Values, 5 );
        LUMEN_CHECK_TRUE( Found == &Values[1] );
    }

    LUMEN_TEST( Algo_Find_Range, NotFound_ReturnsNull )
    {
        TVector<Int32> Values = Canonical();
        const Int32 *Found    = Algo::Find( Values, 999 );
        LUMEN_CHECK_TRUE( Found == nullptr );
    }

    LUMEN_TEST( Algo_Find_Range, EmptyRange_ReturnsNull )
    {
        TVector<Int32> Values;
        const Int32 *Found = Algo::Find( Values, 1 );
        LUMEN_CHECK_TRUE( Found == nullptr );
    }

    LUMEN_TEST( Algo_Find_Range, MutationThroughPointer )
    {
        TVector<Int32> Values = Canonical();
        Int32 *Found          = Algo::Find( Values, 42 );
        LUMEN_CHECK_TRUE( Found != nullptr );
        if ( Found != nullptr )
        {
            *Found = 100;
        }
        LUMEN_CHECK_EQ( Values.back(), 100 );
    }

    LUMEN_TEST( Algo_Find_Range, ConstRangeReturnsConstPointer )
    {
        const TVector<Int32> Values = Canonical();
        const Int32 *Found          = Algo::Find( Values, 8 );
        LUMEN_CHECK_TRUE( Found == &Values[1] );
    }

    LUMEN_TEST( Algo_Find_Range, WorksOnFixedArray )
    {
        TArray<Int32, 4> Values{ { 1, 2, 3, 4 } };
        const Int32 *Found = Algo::Find( Values, 3 );
        LUMEN_CHECK_TRUE( Found == &Values[2] );
    }

    LUMEN_TEST( Algo_Find_Range, WorksOnSpan )
    {
        TVector<Int32> Storage = MakeRange( { 10, 20, 30, 40, 50 } );
        TSpan<Int32> View( Storage.data() + 1, 3 );
        const Int32 *Found = Algo::Find( View, 40 );
        LUMEN_CHECK_TRUE( Found == Storage.data() + 3 );
    }

    LUMEN_TEST( Algo_Find_Range, NonTrivialValueType )
    {
        TVector<FString> Values{ FString( "one" ), FString( "two" ), FString( "three" ) };
        const FString *Found = Algo::Find( Values, FString( "two" ) );
        LUMEN_CHECK_TRUE( Found == &Values[1] );
    }

    /**
     * Range-based FindIfNot
     */

    LUMEN_TEST( Algo_FindIfNot_Range, Found_ReturnsExactPointer )
    {
        TVector<Int32> Values = MakeRange( { 2, 4, 7, 8 } );
        const Int32 *Found    = Algo::FindIfNot( Values, &IsEven );
        LUMEN_CHECK_TRUE( Found == &Values[2] );
        LUMEN_CHECK_EQ( *Found, 7 );
    }

    LUMEN_TEST( Algo_FindIfNot_Range, AllMatch_ReturnsNull )
    {
        TVector<Int32> Values = MakeRange( { 2, 4, 6 } );
        const Int32 *Found    = Algo::FindIfNot( Values, &IsEven );
        LUMEN_CHECK_TRUE( Found == nullptr );
    }

    LUMEN_TEST( Algo_FindIfNot_Range, EmptyRange_ReturnsNull )
    {
        TVector<Int32> Values;
        const Int32 *Found = Algo::FindIfNot( Values, &IsEven );
        LUMEN_CHECK_TRUE( Found == nullptr );
    }

    LUMEN_TEST( Algo_FindIfNot_Range, MutationThroughPointer )
    {
        TVector<Int32> Values = MakeRange( { 2, 4, 7 } );
        Int32 *Found          = Algo::FindIfNot( Values, &IsEven );
        LUMEN_CHECK_TRUE( Found != nullptr );
        if ( Found != nullptr )
        {
            *Found = 0;
        }
        LUMEN_CHECK_EQ( Values[2], 0 );
    }

    /**
     * Range-based *OrNone variants  —  return TOptional<Value> (a COPY, not a pointer).
     */

    LUMEN_TEST( Algo_FindIfOrNone_Range, Found_ContainsValue )
    {
        TVector<Int32> Values = Canonical();
        const auto Result     = Algo::FindIfOrNone( Values, [] ( const Int32 V ) noexcept
        {
            return V == 23;
        } );
        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( *Result, 23 );
    }

    LUMEN_TEST( Algo_FindIfOrNone_Range, NotFound_Empty )
    {
        TVector<Int32> Values = Canonical();
        const auto Result     = Algo::FindIfOrNone( Values, &AlwaysFalse );
        LUMEN_CHECK_FALSE( Result.HasValue() );
    }

    LUMEN_TEST( Algo_FindIfOrNone_Range, EmptyRange )
    {
        TVector<Int32> Values;
        const auto Result = Algo::FindIfOrNone( Values, &AlwaysTrue );
        LUMEN_CHECK_FALSE( Result.HasValue() );
    }

    LUMEN_TEST( Algo_FindOrNone_Range, Found )
    {
        TVector<Int32> Values = Canonical();
        const auto Result     = Algo::FindOrNone( Values, 16 );
        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( *Result, 16 );
    }

    LUMEN_TEST( Algo_FindOrNone_Range, NotFound )
    {
        TVector<Int32> Values = Canonical();
        const auto Result     = Algo::FindOrNone( Values, 999 );
        LUMEN_CHECK_FALSE( Result.HasValue() );
    }

    LUMEN_TEST( Algo_FindIfNotOrNone_Range, Found )
    {
        TVector<Int32> Values = MakeRange( { 2, 4, 9 } );
        const auto Result     = Algo::FindIfNotOrNone( Values, &IsEven );
        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( *Result, 9 );
    }

    LUMEN_TEST( Algo_FindIfNotOrNone_Range, NotFound )
    {
        TVector<Int32> Values = MakeRange( { 2, 4, 6 } );
        const auto Result     = Algo::FindIfNotOrNone( Values, &IsEven );
        LUMEN_CHECK_FALSE( Result.HasValue() );
    }

    LUMEN_TEST( Algo_FindIfOrNone_Range, NonTrivialValueType_CopiesValue )
    {
        TVector<FString> Values{ FString( "a" ), FString( "bb" ), FString( "ccc" ) };
        const auto Result = Algo::FindIfOrNone( Values, [] ( const FString &V )
        {
            return V.size() == 2;
        } );
        LUMEN_CHECK_TRUE( Result.HasValue() );
        LUMEN_CHECK_EQ( *Result, "bb" );
    }

    LUMEN_TEST( Algo_FindIfOrNone_Range, OwningRValueMovesElement )
    {
        TVector<TUniquePtr<Int32>> Values;
        Values.push_back( MakeUnique<Int32>( 1 ) );
        Values.push_back( MakeUnique<Int32>( 42 ) );

        const auto Result = Algo::FindIfOrNone( std::move( Values ), [] ( const TUniquePtr<Int32> &Value ) noexcept
        {
            return Value.IsValid() and *Value == 42;
        } );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( **Result, 42 );
        LUMEN_CHECK_TRUE( Values[0].IsValid() );
        LUMEN_CHECK_FALSE( Values[1].IsValid() );
    }

    LUMEN_TEST( Algo_FindIfOrNone_Range, BorrowedRValueDoesNotMoveElement )
    {
        TVector<FString> Values{ FString( "first" ), FString( "borrowed" ) };
        const auto Result = Algo::FindIfOrNone( TSpan<FString>( Values ), [] ( const FString &Value ) noexcept
        {
            return Value == "borrowed";
        } );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( *Result, "borrowed" );
        LUMEN_CHECK_EQ( Values[1], "borrowed" );
    }

    LUMEN_TEST( Algo_Find_Range, AddressOfIgnoresOverloadedAddressOperator )
    {
        TVector<FOverloadedAddress> Values{ { 1 }, { 42 } };
        FOverloadedAddress *Result = Algo::FindIf( Values, [] ( const FOverloadedAddress &Value ) noexcept
        {
            return Value.Value == 42;
        } );

        LUMEN_CHECK_TRUE( Result == Values.data() + 1 );
    }

    /**
     * LowerBound / UpperBound over sorted ranges.
     */

    /** @brief Sorted sequence with duplicates used by most bound tests. */
    [[nodiscard]] TVector<Int32> SortedWithDuplicates ()
    {
        return MakeRange( { 1, 2, 2, 2, 3, 5 } );
    }

    LUMEN_TEST( Algo_LowerBound_Iter, FirstOfDuplicates )
    {
        TVector<Int32> Values = SortedWithDuplicates();

        const auto It = Algo::LowerBound( Values.begin(), Values.end(), 2 );
        LUMEN_CHECK_TRUE( It == Values.begin() + 1 );
    }

    LUMEN_TEST( Algo_LowerBound_Iter, AbsentValueGivesInsertionPoint )
    {
        TVector<Int32> Values = SortedWithDuplicates();

        LUMEN_CHECK_TRUE( Algo::LowerBound( Values.begin(), Values.end(), 0 ) == Values.begin() );
        LUMEN_CHECK_TRUE( Algo::LowerBound( Values.begin(), Values.end(), 4 ) == Values.begin() + 5 );
        LUMEN_CHECK_TRUE( Algo::LowerBound( Values.begin(), Values.end(), 9 ) == Values.end() );
    }

    LUMEN_TEST( Algo_LowerBound_Iter, EmptyRange )
    {
        TVector<Int32> Values;

        LUMEN_CHECK_TRUE( Algo::LowerBound( Values.begin(), Values.end(), 42 ) == Values.end() );
        LUMEN_CHECK_TRUE( Algo::LowerBound( Values, 42 ) == Values.end() );
    }

    LUMEN_TEST( Algo_UpperBound_Iter, AfterDuplicates )
    {
        TVector<Int32> Values = SortedWithDuplicates();

        const auto It = Algo::UpperBound( Values.begin(), Values.end(), 2 );
        LUMEN_CHECK_TRUE( It == Values.begin() + 4 );
    }

    LUMEN_TEST( Algo_UpperBound_Iter, AbsentValueGivesFirstGreater )
    {
        TVector<Int32> Values = SortedWithDuplicates();

        LUMEN_CHECK_TRUE( Algo::UpperBound( Values.begin(), Values.end(), 0 ) == Values.begin() );
        LUMEN_CHECK_TRUE( Algo::UpperBound( Values.begin(), Values.end(), 4 ) == Values.begin() + 5 );
        LUMEN_CHECK_TRUE( Algo::UpperBound( Values.begin(), Values.end(), 9 ) == Values.end() );
        LUMEN_CHECK_TRUE( Algo::UpperBound( Values.begin(), Values.end(), 5 ) == Values.end() );
    }

    LUMEN_TEST( Algo_LowerBound_Range, AgreesWithIteratorOverload )
    {
        TVector<Int32> Values = SortedWithDuplicates();

        LUMEN_CHECK_TRUE( Algo::LowerBound( Values, 3 ) == Values.begin() + 4 );
        LUMEN_CHECK_TRUE( Algo::UpperBound( Values, 3 ) == Values.begin() + 5 );
        LUMEN_CHECK_TRUE( Algo::LowerBound( Values, 9 ) == Values.end() );
        LUMEN_CHECK_TRUE( Algo::UpperBound( Values, 0 ) == Values.begin() );

        const TVector<Int32> &ConstValues = Values;
        LUMEN_CHECK_TRUE( Algo::LowerBound( ConstValues, 2 ) == ConstValues.begin() + 1 );
        LUMEN_CHECK_EQ( *Algo::UpperBound( TSpan<Int32>( Values ), 2 ), 3 );
    }

    LUMEN_TEST( Algo_LowerBound_Iter, CustomComparatorDescending )
    {
        TVector<Int32> Values = MakeRange( { 9, 7, 7, 4, 1 } );

        LUMEN_CHECK_TRUE( Algo::LowerBound( Values, 7, std::greater<>{} ) == Values.begin() + 1 );
        LUMEN_CHECK_TRUE( Algo::UpperBound( Values, 7, std::greater<>{} ) == Values.begin() + 3 );
        LUMEN_CHECK_TRUE( Algo::LowerBound( Values, 8, std::greater<>{} ) == Values.begin() + 1 );
        LUMEN_CHECK_TRUE( Algo::UpperBound( Values, 8, std::greater<>{} ) == Values.begin() + 1 );
    }

    LUMEN_TEST( Algo_LowerBound_Range, HeterogeneousValueByMember )
    {
        TVector<FKeyedEntry> Entries{ { 1 }, { 2 }, { 2 }, { 4 } };

        const auto ById = [] ( auto &&Left, auto &&Right ) noexcept -> Bool
        {
            if constexpr ( Concepts::CIsSame<std::decay_t<decltype( Left )>, FKeyedEntry> )
            {
                return Left.Id < Right;
            }
            else
            {
                return Left < Right.Id;
            }
        };

        LUMEN_CHECK_TRUE( Algo::LowerBound( Entries, 2, ById ) == Entries.begin() + 1 );
        LUMEN_CHECK_TRUE( Algo::UpperBound( Entries, 2, ById ) == Entries.begin() + 3 );
        LUMEN_CHECK_TRUE( Algo::LowerBound( Entries, 3, ById ) == Entries.begin() + 3 );
    }

    LUMEN_TEST( Algo_LowerBound_Range, MemberPointerProjectionLikeStdRanges )
    {
        TVector<FKeyedEntry> Entries{ { 1 }, { 2 }, { 2 }, { 4 } };

        LUMEN_CHECK_TRUE( Algo::LowerBound( Entries, 2, {}, &FKeyedEntry::Id ) == Entries.begin() + 1 );
        LUMEN_CHECK_TRUE( Algo::UpperBound( Entries, 2, {}, &FKeyedEntry::Id ) == Entries.begin() + 3 );
        LUMEN_CHECK_TRUE( Algo::LowerBound( Entries.begin(), Entries.end(), 2, {}, &FKeyedEntry::Id ) == Entries.begin() + 1 );

        // Projection-only shape: (range, value, projection) and (first, last, value, projection).
        LUMEN_CHECK_TRUE( Algo::UpperBound( Entries, 2, &FKeyedEntry::Id ) == Entries.begin() + 3 );
        LUMEN_CHECK_TRUE( Algo::LowerBound( Entries.begin(), Entries.end(), 2, &FKeyedEntry::Id ) == Entries.begin() + 1 );
        LUMEN_CHECK_TRUE( Algo::UpperBound( Entries.begin(), Entries.end(), 4, &FKeyedEntry::Id ) == Entries.end() );
    }

    LUMEN_TEST( Algo_LowerBound_Range, LambdaProjectionAndCustomComparator )
    {
        TVector<FKeyedEntry> Entries{ { 1 }, { 2 }, { 2 }, { 4 } };
        TVector<FKeyedEntry> Descending{ { 4 }, { 2 }, { 2 }, { 1 } };

        const auto IdOf = [] ( const FKeyedEntry &Entry ) noexcept -> Int32
        {
            return Entry.Id;
        };
        LUMEN_CHECK_TRUE( Algo::LowerBound( Entries, 4, IdOf ) == Entries.begin() + 3 );
        LUMEN_CHECK_TRUE( Algo::UpperBound( Entries, 4, IdOf ) == Entries.end() );

        const auto Greater = [] ( const Int32 Left, const Int32 Right ) noexcept -> Bool
        {
            return Left > Right;
        };
        LUMEN_CHECK_TRUE( Algo::LowerBound( Descending, 2, Greater, &FKeyedEntry::Id ) == Descending.begin() + 1 );
        LUMEN_CHECK_TRUE( Algo::UpperBound( Descending, 2, Greater, &FKeyedEntry::Id ) == Descending.begin() + 3 );
    }

    LUMEN_TEST( Algo_LowerBound_Iter, LogarithmicComparisonCount )
    {
        TVector<Int32> Values( 1000U );
        for ( USize Index = 0U; Index < Values.size(); ++Index )
        {
            Values[Index] = static_cast<Int32>( Index ) * 2;
        }

        USize Comparisons       = 0U;
        const auto CountingLess = [&Comparisons] ( const Int32 Left, const Int32 Right ) noexcept -> Bool
        {
            ++Comparisons;
            return Left < Right;
        };

        const auto Lower = Algo::LowerBound( Values.begin(), Values.end(), 1234, CountingLess );
        LUMEN_CHECK_TRUE( Lower == Values.begin() + 617 );
        LUMEN_CHECK_TRUE( Comparisons > 0U );
        LUMEN_CHECK_TRUE( Comparisons <= 10U );

        Comparisons      = 0U;
        const auto Upper = Algo::UpperBound( Values.begin(), Values.end(), 1234, CountingLess );
        LUMEN_CHECK_TRUE( Upper == Values.begin() + 618 );
        LUMEN_CHECK_TRUE( Comparisons > 0U );
        LUMEN_CHECK_TRUE( Comparisons <= 10U );
    }

    LUMEN_TEST( Algo_LowerBound_Iter, MatchesLinearScanForEverySizeAndNeedle )
    {
        for ( USize Size = 0U; Size <= 65U; ++Size )
        {
            TVector<Int32> Values( Size );
            for ( USize Index = 0U; Index < Size; ++Index )
            {
                Values[Index] = static_cast<Int32>( Index / 2U );
            }

            for ( Int32 Needle = -1; Needle <= static_cast<Int32>( Size ); ++Needle )
            {
                USize ExpectedLower = Size;
                USize ExpectedUpper = Size;
                for ( USize Index = 0U; Index < Size; ++Index )
                {
                    if ( ExpectedLower == Size and Values[Index] >= Needle )
                    {
                        ExpectedLower = Index;
                    }
                    if ( ExpectedUpper == Size and Values[Index] > Needle )
                    {
                        ExpectedUpper = Index;
                    }
                }

                const auto Lower = Algo::LowerBound( Values.begin(), Values.end(), Needle );
                const auto Upper = Algo::UpperBound( Values, Needle );
                LUMEN_CHECK_TRUE( Lower == Values.begin() + static_cast<ISize>( ExpectedLower ) );
                LUMEN_CHECK_TRUE( Upper == Values.begin() + static_cast<ISize>( ExpectedUpper ) );
                LUMEN_CHECK_TRUE( Lower <= Upper );
            }
        }
    }

    /**
     * Cross-overload identity and interop: a refactor that changes one overload in
     * isolation still has to keep it consistent with the other.
     */

    LUMEN_TEST( Algo_Find, RangeAndIteratorOverloadsAgree )
    {
        TVector<Int32> Values = Canonical();

        const Int32 *RangeResult = Algo::FindIf( Values, [] ( const Int32 V ) noexcept
        {
            return V == 16;
        } );
        const auto IterResult    = Algo::FindIf( Values.begin(), Values.end(), [] ( const Int32 V ) noexcept
        {
            return V == 16;
        } );

        LUMEN_CHECK_TRUE( RangeResult != nullptr );
        LUMEN_CHECK_TRUE( IterResult != Values.end() );
        LUMEN_CHECK_TRUE( RangeResult == &*IterResult );
        LUMEN_CHECK_TRUE( IterResult == Values.begin() + 3 );
    }

    LUMEN_TEST( Algo_Find, PointerIteratorOverloadOnReturnedPointer )
    {
        TVector<Int32> Values = Canonical();

        Int32 *Found = Algo::Find( Values, 23 );
        LUMEN_CHECK_TRUE( Found != nullptr );

        const Int32 *Next = Algo::FindIf( Found, Values.data() + Values.size(), [] ( const Int32 V ) noexcept
        {
            return V == 42;
        } );
        LUMEN_CHECK_TRUE( Next == &Values.back() );
    }

} // namespace

} // namespace Lumen

/**
 * @file AlgoTopologicalSortTest.cpp
 * @brief Functional tests for Algo::TopologicalSort.
 */

#include "Tests/UnitTestsAssert.hpp"
#include <Algo/TopologicalSort.hpp>
#include <Tests/UnitTest.hpp>

#include <Templates/Vector.hpp>

#include <initializer_list>

namespace Lumen
{

namespace
{

    /**
     * Helpers
     */

    [[nodiscard]] TVector<UInt32> MakeOrder ( const std::initializer_list<UInt32> InValues )
    {
        return InValues;
    }

    [[nodiscard]] TExpected<TVector<UInt32>, Algo::FTopologicalCycle>
    SortDependencies ( const TVector<TVector<UInt32>> &InDependencies ) noexcept
    {
        return Algo::TopologicalSort( static_cast<UInt32>( InDependencies.size() ),
                                      [&InDependencies] ( const UInt32 InNode, auto &&InEmit ) noexcept
        {
            for ( const UInt32 Prerequisite : InDependencies[InNode] )
            {
                InEmit( Prerequisite );
            }
        } );
    }

    /**
     * Tests
     */

    LUMEN_TEST( Algo_TopologicalSort, EmptyGraph )
    {
        const TVector<TVector<UInt32>> Dependencies;
        const auto Result = SortDependencies( Dependencies );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_TRUE( Result->empty() );
    }

    LUMEN_TEST( Algo_TopologicalSort, SingleNode )
    {
        const TVector<TVector<UInt32>> Dependencies = { {} };
        const auto Result                           = SortDependencies( Dependencies );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_TRUE( *Result == TVector<UInt32>{ 0U } );
    }

    LUMEN_TEST( Algo_TopologicalSort, NoDependenciesKeepsAscendingOrder )
    {
        const TVector<TVector<UInt32>> Dependencies = { {}, {}, {} };
        const auto Result                           = SortDependencies( Dependencies );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_TRUE( *Result == MakeOrder( { 0U, 1U, 2U } ) );
    }

    LUMEN_TEST( Algo_TopologicalSort, ReversedChain )
    {
        const TVector<TVector<UInt32>> Dependencies = { { 1U }, { 2U }, { 3U }, {} };
        const auto Result                           = SortDependencies( Dependencies );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_TRUE( *Result == MakeOrder( { 3U, 2U, 1U, 0U } ) );
    }

    LUMEN_TEST( Algo_TopologicalSort, DiamondIsStable )
    {
        const TVector<TVector<UInt32>> Dependencies = { { 1U, 2U }, { 3U }, { 3U }, {} };
        const auto Result                           = SortDependencies( Dependencies );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_TRUE( *Result == MakeOrder( { 3U, 1U, 2U, 0U } ) );
    }

    LUMEN_TEST( Algo_TopologicalSort, LateReadySmallerIndexJumpsQueue )
    {
        /** Node 0 becomes ready after node 1 and must be emitted before the already-ready node 2. */
        const TVector<TVector<UInt32>> Dependencies = { { 1U }, {}, {} };
        const auto Result                           = SortDependencies( Dependencies );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_TRUE( *Result == MakeOrder( { 1U, 0U, 2U } ) );
    }

    LUMEN_TEST( Algo_TopologicalSort, DuplicatePrerequisiteIsConsistent )
    {
        const TVector<TVector<UInt32>> Dependencies = { { 1U, 1U }, {} };
        const auto Result                           = SortDependencies( Dependencies );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_TRUE( *Result == MakeOrder( { 1U, 0U } ) );
    }

    LUMEN_TEST( Algo_TopologicalSort, CycleReportsBlockedNodes )
    {
        /** Nodes 0 and 1 cycle; node 2 depends on the cycle; node 3 is free. */
        const TVector<TVector<UInt32>> Dependencies = { { 1U }, { 0U }, { 0U }, {} };
        const auto Result                           = SortDependencies( Dependencies );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_TRUE( Result.Error().BlockedNodes == MakeOrder( { 0U, 1U, 2U } ) );
    }

    LUMEN_TEST( Algo_TopologicalSort, SelfDependencyReportsBlockedNode )
    {
        const TVector<TVector<UInt32>> Dependencies = { { 0U }, {} };
        const auto Result                           = SortDependencies( Dependencies );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_TRUE( Result.Error().BlockedNodes == TVector<UInt32>{ 0U } );
    }

} // namespace

} // namespace Lumen

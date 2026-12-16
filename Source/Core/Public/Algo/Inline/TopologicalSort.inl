/**
 * @file TopologicalSort.inl
 * @brief Inline implementation of the stable Kahn topological sort.
 */

#pragma once

#include <Algo/TopologicalSort.hpp>

#include <Templates/BinaryHeap.hpp>
#include <Templates/Invoke.hpp>

#include <utility>

/**
 * Public
 */

template <typename TForEachDependency>
Lumen::TExpected<Lumen::TVector<Lumen::UInt32>, Lumen::Algo::FTopologicalCycle>
Lumen::Algo::TopologicalSort ( const Lumen::UInt32 InNodeCount, TForEachDependency &&InForEachDependency ) noexcept
{
    using FOrder = Lumen::TVector<Lumen::UInt32>;

    if ( InNodeCount == 0U )
    {
        return FOrder{};
    }

    auto &&ForEachDependency = std::forward<TForEachDependency>( InForEachDependency );

    /**
     * INFO: Indegrees[i] counts the prerequisites of node i; Offsets becomes the CSR row starts.
     */
    Lumen::TVector<Lumen::UInt32> Indegrees( InNodeCount, 0U );
    Lumen::TVector<Lumen::USize> Offsets( static_cast<Lumen::USize>( InNodeCount ) + 1U, 0U );
    Lumen::USize EdgeCount = 0U;

    /**
     * INFO: Cursors[P] first counts the dependents of P, then tracks the next write slot in
     *       [Offsets[P], Offsets[P + 1]) during the CSR fill, reusing one node-sized buffer.
     */
    Lumen::TVector<Lumen::USize> Cursors( InNodeCount, 0U );

    {
        for ( Lumen::UInt32 Node = 0U; Node < InNodeCount; ++Node )
        {
            Lumen::Invoke( ForEachDependency, Node,
                           [&Indegrees, &Cursors, &EdgeCount, Node, InNodeCount] ( const Lumen::UInt32 InPrerequisite ) noexcept
            {
                LUMEN_ASSERT( InPrerequisite < InNodeCount );
                ++Indegrees[Node];
                ++Cursors[InPrerequisite];
                ++EdgeCount;
            } );
        }

        Lumen::USize RunningOffset = 0U;
        for ( Lumen::UInt32 Node = 0U; Node < InNodeCount; ++Node )
        {
            Offsets[Node] = RunningOffset;
            RunningOffset += Cursors[Node];
            Cursors[Node] = Offsets[Node];
        }
        Offsets[InNodeCount] = RunningOffset;
    }

    /**
     * INFO: Without edges the sorted order is the identity.
     */
    if ( EdgeCount == 0U )
    {
        FOrder Order( InNodeCount );
        for ( Lumen::UInt32 Node = 0U; Node < InNodeCount; ++Node )
        {
            Order[Node] = Node;
        }
        return Order;
    }

    /**
     * INFO: CSR fill: Dependents[ Offsets[P] .. Offsets[P+1] ) lists every node depending on P.
     */
    Lumen::TVector<Lumen::UInt32> Dependents( EdgeCount );

    for ( Lumen::UInt32 Node = 0U; Node < InNodeCount; ++Node )
    {
        Lumen::Invoke( ForEachDependency, Node,
                       [&Dependents, &Cursors, &Offsets, Node, InNodeCount] ( const Lumen::UInt32 InPrerequisite ) noexcept
        {
            LUMEN_ASSERT( InPrerequisite < InNodeCount );
            LUMEN_ASSERT( Cursors[InPrerequisite] < Offsets[InPrerequisite + 1U] );
            Dependents[Cursors[InPrerequisite]++] = Node;
        } );
    }

    /**
     * INFO: Kahn emission: the heap always releases the smallest ready index first.
     */
    Lumen::TBinaryHeap<Lumen::UInt32> ReadyHeap;
    ReadyHeap.Reserve( InNodeCount );
    for ( Lumen::UInt32 Node = 0U; Node < InNodeCount; ++Node )
    {
        if ( Indegrees[Node] == 0U )
        {
            ReadyHeap.Push( Node );
        }
    }

    FOrder Order;
    Order.reserve( InNodeCount );

    while ( not ReadyHeap.IsEmpty() )
    {
        const Lumen::UInt32 Node = ReadyHeap.Pop();
        Order.push_back( Node );

        for ( Lumen::USize EdgeIndex = Offsets[Node]; EdgeIndex < Offsets[Node + 1U]; ++EdgeIndex )
        {
            const Lumen::UInt32 Dependent = Dependents[EdgeIndex];
            if ( --Indegrees[Dependent] == 0U )
            {
                ReadyHeap.Push( Dependent );
            }
        }
    }

    if ( Order.size() != static_cast<Lumen::USize>( InNodeCount ) )
    {
        Lumen::TVector<Lumen::UInt32> BlockedNodes;
        BlockedNodes.reserve( static_cast<Lumen::USize>( InNodeCount ) - Order.size() );
        for ( Lumen::UInt32 Node = 0U; Node < InNodeCount; ++Node )
        {
            if ( Indegrees[Node] != 0U )
            {
                BlockedNodes.push_back( Node );
            }
        }
        return Lumen::TUnexpected<Lumen::Algo::FTopologicalCycle>( Lumen::Algo::FTopologicalCycle{ std::move( BlockedNodes ) } );
    }

    return Order;
}

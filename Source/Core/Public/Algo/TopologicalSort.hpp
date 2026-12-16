/**
 * @file TopologicalSort.hpp
 * @brief Stable Kahn topological sort over node indices.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>
#include <Core/CoreTypes.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Algo
{

    /**
     * @struct FTopologicalCycle
     * @brief Nodes still blocked when Kahn's algorithm stops (a cycle or a dependency on one).
     */
    struct FTopologicalCycle final
    {
        TVector<UInt32> BlockedNodes;
    };

    /**
     * @brief Stable Kahn sort over InNodeCount nodes; InForEachDependency( Node, Emit ) emits each
     *        prerequisite of Node. Ready nodes are released in ascending index order (deterministic).
     * @details InForEachDependency is invoked twice per node (counting pass, then CSR fill pass) and
     *          must emit the same prerequisites on every call. Every emitted prerequisite must be a
     *          valid node index below InNodeCount, and the callback must not throw. A prerequisite
     *          emitted twice is counted twice on both sides, so duplicates are consistent. Auxiliary
     *          memory is O(InNodeCount + edge count) in flat buffers allocated once per call.
     * @param InNodeCount The number of nodes, indices in [0, InNodeCount).
     * @param InForEachDependency Calls Emit( Prerequisite ) for each prerequisite of the given node.
     * @return Node indices in dependency order, or the blocked set on a cycle.
     */
    template <typename TForEachDependency>
    [[nodiscard]] TExpected<TVector<UInt32>, FTopologicalCycle>
    TopologicalSort ( UInt32 InNodeCount, TForEachDependency &&InForEachDependency ) noexcept;

} // namespace Algo

} // namespace Lumen

#include "Inline/TopologicalSort.inl"

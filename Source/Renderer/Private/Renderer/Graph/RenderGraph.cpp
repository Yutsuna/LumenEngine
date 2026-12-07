/**
 * @file RenderGraph.cpp
 * @brief Implements one-time arena reservation for render graph storage.
 */

#include <Renderer/Graph/RenderGraph.hpp>

/**
 * Public
 */

Lumen::FRenderGraph::FRenderGraph ( const FRenderGraphCapacities &InCapacities ) noexcept : Capacities( InCapacities )
{
    /**
     * INFO: Reserve arena for render graph storage.
     */

    Passes.reserve( Capacities.PassCount );
    Resources.reserve( Capacities.ResourceCount );
    AccessNodes.reserve( Capacities.PassCount * ( Capacities.ReadCountPerPass + Capacities.WriteCountPerPass ) );
    PassStates.reserve( Capacities.PassCount );
    ResourceStates.resize( Capacities.ResourceCount );
    ResourceWriters.resize( Capacities.ResourceCount );

    /**
     * INFO: Reserve arena for topological order storage.
     */

    TopologicalOrder.reserve( Capacities.PassCount );
    ExecutionOrder.reserve( Capacities.PassCount );
    ReadyHeap.Reserve( Capacities.PassCount );
    CullingStack.reserve( Capacities.PassCount );
    PassSegmentIndices.resize( Capacities.PassCount, InvalidRenderQueueSegmentIndex );

    /**
     * INFO: Reserve arena for transient batch storage.
     */

    Transitions.reserve( Capacities.TransitionCount );
    QueueSegments.reserve( Capacities.PassCount );
    QueueDependencies.reserve( Capacities.QueueDependencyCount );
    TransientBatch.Requests.reserve( Capacities.ResourceCount );
    TransientRequestMap.reserve( Capacities.ResourceCount );
}

/* */

const Lumen::FRenderGraphCapacities &Lumen::FRenderGraph::GetCapacities () const noexcept
{
    return Capacities;
}

/* */

void Lumen::FRenderGraph::Reset () noexcept
{
    /**
     * INFO: Clear pass state
     */

    Passes.clear();
    Resources.clear();
    AccessNodes.clear();

    /**
     * NOTE: resize() is safe after a moved-from graph: it restores the fixed compiler scratch size without growing.
     */

    ResourceStates.assign( Capacities.ResourceCount, FResourceCompilerState{} );
    ResourceWriters.assign( Capacities.ResourceCount, 0U );
    PassSegmentIndices.assign( Capacities.PassCount, InvalidRenderQueueSegmentIndex );

    /**
     * INFO: Clear graph state
     */

    TopologicalOrder.clear();
    ExecutionOrder.clear();
    ReadyHeap.Clear();
    CullingStack.clear();

    /**
     * INFO: Clear transient batch state
     */

    Transitions.clear();
    QueueSegments.clear();
    QueueDependencies.clear();
    TransientBatch.Requests.clear();
    TransientRequestMap.clear();

    NextResourceGeneration = 1U;
}

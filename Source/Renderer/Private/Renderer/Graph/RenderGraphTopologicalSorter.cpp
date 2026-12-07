/**
 * @file RenderGraphTopologicalSorter.cpp
 * @brief Implements deterministic Kahn ordering over the pass DAG.
 */

#include <Renderer/Graph/RenderGraphTopologicalSorter.hpp>

#include <Renderer/Graph/RenderGraph.hpp>
#include <Renderer/Graph/RenderGraphCompileError.hpp>

/**
 * Public
 */

Lumen::FTopologicalSorter::FTopologicalSorter ( FRenderGraph &InGraph ) noexcept : Graph( InGraph )
{
    /* */
}

/* */

Lumen::FRenderExpected Lumen::FTopologicalSorter::Run ( const Bool bActiveOnly ) noexcept
{
    /**
     * INFO: Select and clear the output order for this run.
     */

    TVector<UInt32> &Output = bActiveOnly ? Graph.ExecutionOrder : Graph.TopologicalOrder;
    Output.clear();

    /**
     * INFO: Seed the ready heap, then emit the passes in deterministic order.
     */

    const USize ExpectedCount = SeedReadyPasses( bActiveOnly );
    EmitReadyPasses( bActiveOnly, Output );

    /**
     * INFO: Report a dependency cycle if not every counted pass was emitted.
     */

    if ( Output.size() != ExpectedCount )
    {
        return FindCycleError( bActiveOnly );
    }

    /**
     * INFO: Assign topological positions for the active execution order.
     */

    if ( bActiveOnly )
    {
        AssignTopologicalPositions( Output );
    }
    return {};
}

/**
 * Private
 */

Lumen::Bool Lumen::FTopologicalSorter::IsCounted ( const FRenderPass &InPass, const Bool bActiveOnly ) const noexcept
{
    return not bActiveOnly or Graph.PassStates.at( InPass.Ordinal ).bActive;
}

/* */

Lumen::USize Lumen::FTopologicalSorter::SeedReadyPasses ( const Bool bActiveOnly ) noexcept
{
    /**
     * INFO: Clear the ready heap and reset the topological positions.
     */

    Graph.ReadyHeap.Clear();
    USize ExpectedCount = 0U;
    for ( FRenderPass &Pass : Graph.Passes )
    {
        Pass.TopologicalPosition = InvalidRenderPassOrdinal;

        /**
         * INFO: Skip passes excluded by the active-only filter.
         */

        if ( not IsCounted( Pass, bActiveOnly ) )
        {
            continue;
        }

        /**
         * INFO: Count the pass and initialize its incoming dependency count.
         */

        ++ExpectedCount;
        Graph.PassStates.at( Pass.Ordinal ).IncomingDependencyCount = static_cast<UInt32>( Pass.Dependencies.size() );

        /**
         * INFO: Seed the heap with passes that have no dependencies.
         */

        if ( Pass.Dependencies.empty() )
        {
            Graph.ReadyHeap.Push( Pass.Ordinal );
        }
    }
    return ExpectedCount;
}

/* */

void Lumen::FTopologicalSorter::EmitReadyPasses ( const Bool bActiveOnly, TVector<UInt32> &InOutOutput ) noexcept
{
    /**
     * INFO: Emit the ready passes in heap order until none remain.
     */

    while ( not Graph.ReadyHeap.IsEmpty() )
    {
        const UInt32 Ordinal = Graph.ReadyHeap.Pop();
        InOutOutput.push_back( Ordinal );
        /**
         * INFO: Release each dependent of the emitted pass.
         */

        for ( const UInt32 Dependent : Graph.Passes.at( Ordinal ).Dependents )
        {
            ReleaseDependent( Dependent, bActiveOnly );
        }
    }
}

/* */

void Lumen::FTopologicalSorter::ReleaseDependent ( const UInt32 InDependent, const Bool bActiveOnly ) noexcept
{
    /**
     * INFO: Ignore inactive dependents in active-only mode.
     */

    if ( bActiveOnly and not Graph.PassStates.at( InDependent ).bActive )
    {
        return;
    }

    /**
     * INFO: Decrement the incoming count and queue the dependent when it reaches zero.
     */

    UInt32 &Incoming = Graph.PassStates.at( InDependent ).IncomingDependencyCount;
    if ( --Incoming == 0U )
    {
        Graph.ReadyHeap.Push( InDependent );
    }
}

/* */

Lumen::FRenderExpected Lumen::FTopologicalSorter::FindCycleError ( const Bool bActiveOnly ) const noexcept
{
    /**
     * INFO: Find a counted pass still waiting on a dependency to report the cycle.
     */

    for ( const FRenderPass &Pass : Graph.Passes )
    {
        if ( IsCounted( Pass, bActiveOnly ) and Graph.PassStates.at( Pass.Ordinal ).IncomingDependencyCount != 0U )
        {
            /**
             * INFO: Report the stalled pass and its first dependency.
             */

            const UInt32 Related = Pass.Dependencies.empty() ? InvalidRenderPassOrdinal : Pass.Dependencies.front();
            return MakeCompileError( ERenderErrorCode::DependencyCycle, Pass.Ordinal, InvalidRenderResourceIndex, Related );
        }
    }
    return MakeCompileError( ERenderErrorCode::DependencyCycle );
}

/* */

void Lumen::FTopologicalSorter::AssignTopologicalPositions ( const TVector<UInt32> &InOutput ) const noexcept
{
    /**
     * INFO: Assign each emitted pass its position in the output order.
     */

    for ( USize Position = 0U; Position < InOutput.size(); ++Position )
    {
        Graph.Passes.at( InOutput.at( Position ) ).TopologicalPosition = static_cast<UInt32>( Position );
    }
}

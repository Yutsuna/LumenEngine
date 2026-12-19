/**
 * @file RenderGraphTopologicalSorter.cpp
 * @brief Adapts Algo::TopologicalSort to the pass graph (active-only filtering included).
 */

#include <Renderer/Graph/RenderGraphTopologicalSorter.hpp>

#include <Algo/TopologicalSort.hpp>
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
     * INFO: Reset every topological position; only the active run reassigns the counted ones.
     */

    for ( FRenderPass &Pass : Graph.Passes )
    {
        Pass.TopologicalPosition = InvalidRenderPassOrdinal;
    }

    TVector<UInt32> &Output = bActiveOnly ? Graph.ExecutionOrder : Graph.TopologicalOrder;
    Output.clear();

    /**
     * INFO: In active-only mode the counted passes are compacted to dense indices. The culler
     *       keeps the active set dependency-closed, so every dependency of a counted pass is
     *       counted. In the full run pass ordinals already are the dense indices.
     */

    TVector<UInt32> CountedOrdinals;

    /**
     * INFO: On a cycle, report the first blocked pass (blocked nodes are ascending, and so are
     *       the ordinals behind them); on success translate compact indices back to ordinals
     *       and assign topological positions for the active execution order.
     */

    using FSorted     = TExpected<TVector<UInt32>, Algo::FTopologicalCycle>;
    const auto Finish = [this, &Output, &CountedOrdinals, bActiveOnly] ( FSorted &&InSorted ) noexcept -> FRenderExpected
    {
        if ( not InSorted )
        {
            const UInt32 BlockedIndex = InSorted.Error().BlockedNodes.front();
            return FindCycleError( bActiveOnly ? CountedOrdinals[BlockedIndex] : BlockedIndex );
        }

        Output.reserve( InSorted->size() );
        for ( const UInt32 CompactIndex : *InSorted )
        {
            Output.push_back( bActiveOnly ? CountedOrdinals[CompactIndex] : CompactIndex );
        }

        if ( bActiveOnly )
        {
            AssignTopologicalPositions( Output );
        }
        return {};
    };

    if ( bActiveOnly )
    {
        CountedOrdinals.reserve( Graph.Passes.size() );
        TVector<UInt32> CompactIndexByOrdinal( Graph.Passes.size(), InvalidRenderPassOrdinal );

        for ( const FRenderPass &Pass : Graph.Passes )
        {
            if ( IsCounted( Pass, true ) )
            {
                CompactIndexByOrdinal[Pass.Ordinal] = static_cast<UInt32>( CountedOrdinals.size() );
                CountedOrdinals.push_back( Pass.Ordinal );
            }
        }

        return Finish( Algo::TopologicalSort(
            static_cast<UInt32>( CountedOrdinals.size() ),
            [this, &CountedOrdinals, &CompactIndexByOrdinal] ( const UInt32 InNode, auto &&InEmit ) noexcept
        {
            for ( const UInt32 Dependency : Graph.Passes.at( CountedOrdinals[InNode] ).Dependencies )
            {
                const UInt32 CompactIndex = CompactIndexByOrdinal[Dependency];
                LUMEN_ASSERT( CompactIndex != InvalidRenderPassOrdinal );
                if ( CompactIndex != InvalidRenderPassOrdinal )
                {
                    InEmit( CompactIndex );
                }
            }
        } ) );
    }

    return Finish( Algo::TopologicalSort( static_cast<UInt32>( Graph.Passes.size() ),
                                          [this] ( const UInt32 InNode, auto &&InEmit ) noexcept
    {
        for ( const UInt32 Dependency : Graph.Passes.at( InNode ).Dependencies )
        {
            InEmit( Dependency );
        }
    } ) );
}

/**
 * Private
 */

Lumen::Bool Lumen::FTopologicalSorter::IsCounted ( const FRenderPass &InPass, const Bool bActiveOnly ) const noexcept
{
    return not bActiveOnly or Graph.PassStates.at( InPass.Ordinal ).bActive;
}

/* */

Lumen::FRenderExpected Lumen::FTopologicalSorter::FindCycleError ( const UInt32 InBlockedOrdinal ) const noexcept
{
    /**
     * INFO: Report the blocked pass and its first dependency.
     */

    const FRenderPass &BlockedPass = Graph.Passes.at( InBlockedOrdinal );
    const UInt32 Related = BlockedPass.Dependencies.empty() ? InvalidRenderPassOrdinal : BlockedPass.Dependencies.front();
    return MakeCompileError( ERenderErrorCode::DependencyCycle, InBlockedOrdinal, InvalidRenderResourceIndex, Related );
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

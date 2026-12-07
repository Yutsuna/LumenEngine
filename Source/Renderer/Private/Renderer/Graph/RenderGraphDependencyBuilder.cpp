/**
 * @file RenderGraphDependencyBuilder.cpp
 * @brief Implements the resource-hazard dependency stage.
 */

#include <Renderer/Graph/RenderGraphDependencyBuilder.hpp>

#include <Renderer/Graph/RenderGraph.hpp>
#include <Renderer/Graph/RenderGraphCompileError.hpp>

#include <Algo/Find.hpp>
#include <Algo/ForEach.hpp>

/**
 * Public
 */

Lumen::FResourceDependencyBuilder::FResourceDependencyBuilder ( FRenderGraph &InGraph ) noexcept : Graph( InGraph )
{
    /* */
}

/* */

Lumen::FRenderExpected Lumen::FResourceDependencyBuilder::Build () noexcept
{
    /**
     * INFO: Reset the access nodes and per-resource compiler states.
     */

    Graph.AccessNodes.clear();
    Algo::ForEach( Graph.ResourceStates, [] ( FRenderGraph::FResourceCompilerState &InState ) noexcept
    {
        InState = FRenderGraph::FResourceCompilerState{};
    } );

    /**
     * INFO: Build the dependency graph from each pass in declaration order.
     */

    for ( FRenderPass &Pass : Graph.Passes )
    {
        LUMEN_TRY_EXPECT_ERROR( AddPassAccesses( Pass ) );
    }
    return {};
}

/**
 * Private
 */

Lumen::FRenderExpected Lumen::FResourceDependencyBuilder::AddPassAccesses ( FRenderPass &InPass ) noexcept
{
    /**
     * INFO: Add dependencies for the pass reads, then its writes.
     */

    for ( const FRenderResourceAccess &Access : InPass.Reads )
    {
        LUMEN_TRY_EXPECT_ERROR( AddAccessDependency( InPass, Access, false ) );
    }
    for ( const FRenderResourceAccess &Access : InPass.Writes )
    {
        LUMEN_TRY_EXPECT_ERROR( AddAccessDependency( InPass, Access, true ) );
    }
    return {};
}

/* */

Lumen::FRenderExpected Lumen::FResourceDependencyBuilder::AddAccessDependency ( FRenderPass &InPass,
                                                                                const FRenderResourceAccess &InAccess,
                                                                                const Bool bWrite ) noexcept
{
    /**
     * INFO: Retrieve the previous access state for the resource.
     */

    auto &ResourceState         = Graph.ResourceStates.at( InAccess.Resource.Index );
    const UInt32 PreviousIndex  = ResourceState.LastAccess;
    const UInt32 LastWriteIndex = ResourceState.LastWriteAccess;

    /**
     * INFO: Add the hazard dependency from preceding accesses to this pass.
     */

    if ( bWrite )
    {
        LUMEN_TRY_EXPECT_ERROR( AddWriteDependencies( InPass, ResourceState.FirstAccess, LastWriteIndex ) );
    }
    else
    {
        LUMEN_TRY_EXPECT_ERROR(
            AddReadDependency( InPass, InAccess, Graph.Resources.at( InAccess.Resource.Index ), LastWriteIndex ) );
    }

    /**
     * INFO: Add any state-change dependency, then record this access in the chain.
     */

    LUMEN_TRY_EXPECT_ERROR( AddStateChangeDependency( InPass, InAccess, PreviousIndex ) );
    AppendAccessNode( InPass, InAccess, bWrite, PreviousIndex );
    return {};
}

/* */

Lumen::FRenderExpected Lumen::FResourceDependencyBuilder::AddWriteDependencies ( const FRenderPass &InPass,
                                                                                 const UInt32 InFirstAccess,
                                                                                 const UInt32 InLastWriteAccess ) noexcept
{
    UInt32 AccessIndex = InFirstAccess;

    /**
     * INFO: Add the dependency from the last preceding write, if any, and continue from the next access.
     */

    if ( InLastWriteAccess != InvalidRenderResourceIndex )
    {
        LUMEN_TRY_EXPECT_ERROR( AddDependency( Graph.AccessNodes.at( InLastWriteAccess ).PassOrdinal, InPass.Ordinal ) );
        AccessIndex = Graph.AccessNodes.at( InLastWriteAccess ).Next;
    }

    /**
     * INFO: Add dependencies from preceding reads in the remaining access chain.
     */

    while ( AccessIndex != InvalidRenderResourceIndex )
    {
        const FRenderGraph::FAccessNode &Node = Graph.AccessNodes.at( AccessIndex );
        if ( not Node.bWrite )
        {
            LUMEN_TRY_EXPECT_ERROR( AddDependency( Node.PassOrdinal, InPass.Ordinal ) );
        }
        AccessIndex = Node.Next;
    }
    return {};
}

/* */

Lumen::FRenderExpected Lumen::FResourceDependencyBuilder::AddReadDependency ( const FRenderPass &InPass,
                                                                              const FRenderResourceAccess &InAccess,
                                                                              const FRenderResource &InResource,
                                                                              const UInt32 InLastWriteAccess ) noexcept
{
    /**
     * INFO: Add the dependency from the last preceding write, if any.
     */

    if ( InLastWriteAccess != InvalidRenderResourceIndex )
    {
        return AddDependency( Graph.AccessNodes.at( InLastWriteAccess ).PassOrdinal, InPass.Ordinal );
    }

    /**
     * INFO: Reject a read from a non-imported resource with no preceding write.
     */

    if ( not InResource.bImported )
    {
        return MakeCompileError( ERenderErrorCode::ReadBeforeWrite, InPass.Ordinal, InAccess.Resource.Index );
    }
    return {};
}

/* */

Lumen::FRenderExpected Lumen::FResourceDependencyBuilder::AddStateChangeDependency ( const FRenderPass &InPass,
                                                                                     const FRenderResourceAccess &InAccess,
                                                                                     const UInt32 InPreviousAccess ) noexcept
{
    /**
     * INFO: Return early when there is no preceding access.
     */

    if ( InPreviousAccess == InvalidRenderResourceIndex )
    {
        return {};
    }
    const FRenderGraph::FAccessNode &Previous = Graph.AccessNodes.at( InPreviousAccess );

    /**
     * INFO: Add a dependency when the state or queue differs from the preceding access.
     */

    if ( Previous.State != InAccess.State or Previous.Queue != InPass.Desc.Queue )
    {
        return AddDependency( Previous.PassOrdinal, InPass.Ordinal );
    }
    return {};
}

/* */

void Lumen::FResourceDependencyBuilder::AppendAccessNode ( const FRenderPass &InPass,
                                                           const FRenderResourceAccess &InAccess,
                                                           const Bool bWrite,
                                                           const UInt32 InPreviousAccess ) noexcept
{
    /**
     * INFO: Append a new access node for this access.
     */

    auto &ResourceState       = Graph.ResourceStates.at( InAccess.Resource.Index );
    const UInt32 CurrentIndex = static_cast<UInt32>( Graph.AccessNodes.size() );
    Graph.AccessNodes.push_back( FRenderGraph::FAccessNode{
        .PassOrdinal   = InPass.Ordinal,
        .ResourceIndex = InAccess.Resource.Index,
        .Previous      = InPreviousAccess,
        .Next          = InvalidRenderResourceIndex,
        .State         = InAccess.State,
        .Queue         = InPass.Desc.Queue,
        .bWrite        = bWrite,
    } );

    /**
     * INFO: Link the new node into the per-resource access chain.
     */

    if ( InPreviousAccess == InvalidRenderResourceIndex )
    {
        ResourceState.FirstAccess = CurrentIndex;
    }
    else
    {
        Graph.AccessNodes.at( InPreviousAccess ).Next = CurrentIndex;
    }

    /**
     * INFO: Update the last-access state, including the last write when applicable.
     */

    ResourceState.LastAccess = CurrentIndex;
    if ( bWrite )
    {
        ResourceState.LastWriteAccess = CurrentIndex;
    }
}

/* */

Lumen::FRenderExpected Lumen::FResourceDependencyBuilder::AddDependency ( const UInt32 InBefore, const UInt32 InAfter ) noexcept
{
    /**
     * INFO: Reject a dependency from a pass to itself.
     */

    if ( InBefore == InAfter )
    {
        return MakeCompileError( ERenderErrorCode::DependencyCycle, InBefore, InvalidRenderResourceIndex, InAfter );
    }

    FRenderPass &Before = Graph.Passes.at( InBefore );
    FRenderPass &After  = Graph.Passes.at( InAfter );

    /**
     * INFO: Skip the dependency if it is already recorded.
     */

    if ( Algo::Find( Before.Dependents, InAfter ) != nullptr )
    {
        return {};
    }

    /**
     * INFO: Check the per-pass dependency capacity limits.
     */

    if ( Before.Dependents.size() >= Graph.Capacities.DependencyCountPerPass or
         After.Dependencies.size() >= Graph.Capacities.DependencyCountPerPass )
    {
        return MakeCompileError( ERenderErrorCode::CapacityExceeded, InBefore, InvalidRenderResourceIndex, InAfter );
    }

    /**
     * INFO: Record the dependency on both passes.
     */

    Before.Dependents.push_back( InAfter );
    After.Dependencies.push_back( InBefore );
    return {};
}

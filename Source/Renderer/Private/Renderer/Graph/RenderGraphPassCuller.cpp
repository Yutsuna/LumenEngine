/**
 * @file RenderGraphPassCuller.cpp
 * @brief Implements dead-pass elimination by reverse reachability.
 */

#include <Renderer/Graph/RenderGraphPassCuller.hpp>

#include <Renderer/Graph/RenderGraph.hpp>
#include <Renderer/Graph/RenderGraphCompileError.hpp>

#include <Algo/ForEach.hpp>

/**
 * Public
 */

Lumen::FPassCuller::FPassCuller ( FRenderGraph &InGraph ) noexcept : Graph( InGraph )
{
}

Lumen::FRenderExpected Lumen::FPassCuller::Build () noexcept
{
    ResetPassActivity();
    MarkSideEffectPasses();
    MarkExportedWriters();
    LUMEN_TRY_EXPECT_ERROR( ValidateExportedResources() );
    PropagateKeptDependencies();
    PublishPassActivity();
    return {};
}

/**
 * Private
 */

void Lumen::FPassCuller::ResetPassActivity () noexcept
{
    Graph.CullingStack.clear();
    Algo::ForEach( Graph.Passes, [this] ( FRenderPass &InPass ) noexcept
    {
        Graph.PassStates.at( InPass.Ordinal ).bActive = false;
        InPass.bActive                                = false;
    } );
}

void Lumen::FPassCuller::KeepPass ( const UInt32 InOrdinal ) noexcept
{
    if ( not Graph.PassStates.at( InOrdinal ).bActive )
    {
        Graph.PassStates.at( InOrdinal ).bActive = true;
        Graph.CullingStack.push_back( InOrdinal );
    }
}

void Lumen::FPassCuller::MarkSideEffectPasses () noexcept
{
    for ( const FRenderPass &Pass : Graph.Passes )
    {
        if ( Pass.Desc.bHasSideEffects )
        {
            KeepPass( Pass.Ordinal );
        }
    }
}

void Lumen::FPassCuller::MarkExportedWriters () noexcept
{
    Algo::ForEach( Graph.ResourceWriters, [] ( UInt8 &InHasWriter ) noexcept
    {
        InHasWriter = 0U;
    } );
    for ( const FRenderPass &Pass : Graph.Passes )
    {
        for ( const FRenderResourceAccess &Access : Pass.Writes )
        {
            if ( Graph.Resources.at( Access.Resource.Index ).bExported )
            {
                Graph.ResourceWriters.at( Access.Resource.Index ) = 1U;
                KeepPass( Pass.Ordinal );
            }
        }
    }
}

Lumen::FRenderExpected Lumen::FPassCuller::ValidateExportedResources () const noexcept
{
    for ( const FRenderResource &Resource : Graph.Resources )
    {
        if ( Resource.bExported and not Resource.bImported and Graph.ResourceWriters.at( Resource.Handle.Index ) == 0U )
        {
            return MakeCompileError( ERenderErrorCode::ExportNotProduced, InvalidRenderPassOrdinal, Resource.Handle.Index );
        }
    }
    return {};
}

void Lumen::FPassCuller::PropagateKeptDependencies () noexcept
{
    while ( not Graph.CullingStack.empty() )
    {
        const UInt32 Ordinal = Graph.CullingStack.back();
        Graph.CullingStack.pop_back();
        for ( const UInt32 Dependency : Graph.Passes.at( Ordinal ).Dependencies )
        {
            KeepPass( Dependency );
        }
    }
}

void Lumen::FPassCuller::PublishPassActivity () noexcept
{
    for ( FRenderPass &Pass : Graph.Passes )
    {
        Pass.bActive = Graph.PassStates.at( Pass.Ordinal ).bActive;
    }
}

/**
 * @file RenderGraphLifetimeBuilder.cpp
 * @brief Implements lifetime computation and transient request collection.
 */

#include <Renderer/Graph/RenderGraphLifetimeBuilder.hpp>

#include <Renderer/Graph/RenderGraph.hpp>
#include <Renderer/Graph/RenderGraphCompileError.hpp>

#include <Algo/ForEach.hpp>

/**
 * Public
 */

Lumen::FLifetimeBuilder::FLifetimeBuilder ( FRenderGraph &InGraph ) noexcept : Graph( InGraph )
{
    /* */
}

/* */

Lumen::FRenderExpected Lumen::FLifetimeBuilder::Build () noexcept
{
    ResetResources();
    ScanLifetimes();
    LUMEN_TRY_EXPECT_ERROR( CollectTransientRequests() );
    if ( not Graph.TransientBatch.Validate() )
    {
        return MakeCompileError( ERenderErrorCode::InvalidTransientBatch );
    }
    return {};
}

/**
 * Private
 */

void Lumen::FLifetimeBuilder::ResetResources () noexcept
{
    Graph.TransientBatch.Requests.clear();
    Graph.TransientRequestMap.clear();
    Algo::ForEach( Graph.Resources, [] ( FRenderResource &InResource ) noexcept
    {
        InResource.bActive               = false;
        InResource.Lifetime              = RHI::FRHIResourceLifetime{};
        InResource.TransientRequestIndex = InvalidRenderResourceIndex;
    } );
}

/* */

void Lumen::FLifetimeBuilder::ScanLifetimes () noexcept
{
    for ( USize Position = 0U; Position < Graph.ExecutionOrder.size(); ++Position )
    {
        TouchPassAccesses( Graph.Passes.at( Graph.ExecutionOrder.at( Position ) ), Position );
    }
}

/* */

void Lumen::FLifetimeBuilder::TouchPassAccesses ( const FRenderPass &InPass, const USize InPosition ) noexcept
{
    for ( const FRenderResourceAccess &Access : InPass.Reads )
    {
        TouchResource( Graph.Resources.at( Access.Resource.Index ), InPosition );
    }
    for ( const FRenderResourceAccess &Access : InPass.Writes )
    {
        TouchResource( Graph.Resources.at( Access.Resource.Index ), InPosition );
    }
}

/* */

void Lumen::FLifetimeBuilder::TouchResource ( FRenderResource &InOutResource, const USize InPosition ) noexcept
{
    if ( not InOutResource.bActive )
    {
        InOutResource.bActive        = true;
        InOutResource.Lifetime.Begin = static_cast<UInt64>( InPosition );
    }
    InOutResource.Lifetime.End = static_cast<UInt64>( InPosition + 1U );
}

/* */

Lumen::FRenderExpected Lumen::FLifetimeBuilder::CollectTransientRequests () noexcept
{
    for ( FRenderResource &Resource : Graph.Resources )
    {
        /**
         * INFO: Skip inactive resources and imported resources.
         */

        if ( not Resource.bActive )
        {
            LUMEN_TRY_EXPECT_ERROR( ValidateIdleImportedResource( Resource ) );
            continue;
        }

        /**
         * INFO: Skip imported resources.
         */

        if ( Resource.bImported )
        {
            continue;
        }

        /**
         * INFO: Record the transient request index and push the resource descriptor.
         */

        Resource.TransientRequestIndex = static_cast<UInt32>( Graph.TransientBatch.Requests.size() );
        Graph.TransientBatch.Requests.push_back(
            RHI::FRHITransientDesc{ .Requirements = Resource.Desc.Requirements, .Lifetime = Resource.Lifetime } );
        Graph.TransientRequestMap.push_back( Resource.Handle );
    }
    return {};
}

/* */

Lumen::FRenderExpected Lumen::FLifetimeBuilder::ValidateIdleImportedResource ( const FRenderResource &InResource ) const noexcept
{
    if ( InResource.bExported and InResource.bImported and
         ( InResource.Binding.InitialState != InResource.Binding.FinalState or
           InResource.Binding.InitialQueue != InResource.Binding.FinalQueue ) )
    {
        return MakeCompileError( ERenderErrorCode::InvalidTransition, InvalidRenderPassOrdinal, InResource.Handle.Index );
    }
    return {};
}

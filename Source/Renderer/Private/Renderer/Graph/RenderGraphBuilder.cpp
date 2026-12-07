/**
 * @file RenderGraphBuilder.cpp
 * @brief Implements checked, capacity-bounded render graph declaration.
 */

#include <Renderer/Graph/RenderGraphBuilder.hpp>

#include <Renderer/Graph/RenderGraphCompileError.hpp>
#include <Renderer/Graph/RenderGraphCompiler.hpp>

#include <Algo/Any.hpp>
#include <Algo/Find.hpp>

/**
 * Private
 */

namespace
{

inline Lumen::Bool IsQueueValid ( const Lumen::RHI::ERHIQueueType InQueue ) noexcept
{
    return InQueue < Lumen::RHI::ERHIQueueType::Count;
}

/* */

inline Lumen::Bool IsDeclaredStateValid ( const Lumen::RHI::ERHIResourceState InState ) noexcept
{
    return InState != Lumen::RHI::ERHIResourceState::Undefined and Lumen::RHI::IsValidRHIResourceState( InState );
}

} // namespace

/**
 * Public
 */

Lumen::FRenderGraphBuilder::FRenderGraphBuilder ( const FRenderGraphCapacities &InCapacities ) noexcept : Graph( InCapacities )
{
    /* */
}

/* */

Lumen::TExpected<Lumen::FRenderResourceHandle, Lumen::FRenderError>
Lumen::FRenderGraphBuilder::AddResource ( FRenderResource &&InResource ) noexcept
{
    if ( bCompiled )
    {
        return MakeCompileError( ERenderErrorCode::GraphAlreadyCompiled );
    }

    if ( Graph.Resources.size() >= Graph.Capacities.ResourceCount or Graph.Resources.size() >= InvalidRenderResourceIndex or
         Graph.NextResourceGeneration == 0U )
    {
        return MakeCompileError( ERenderErrorCode::CapacityExceeded );
    }

    /**
     * INFO: Add the resource to the graph.
     */

    InResource.Handle = { .Index = static_cast<UInt32>( Graph.Resources.size() ), .Generation = Graph.NextResourceGeneration };
    ++Graph.NextResourceGeneration;

    const FRenderResourceHandle Handle = InResource.Handle;
    Graph.Resources.push_back( std::move( InResource ) );

    return Handle;
}

/* */

Lumen::TExpected<Lumen::FRenderResourceHandle, Lumen::FRenderError>
Lumen::FRenderGraphBuilder::CreateTransient ( const FRenderResourceDesc &InDesc ) noexcept
{
    Bool bValidDescriptor = InDesc.Requirements.ToAllocationDesc().HasValue();
    RHI::FRHISubresourceRange Range;

    /**
     * INFO: Check if the resource descriptor is valid.
     */

    if ( std::holds_alternative<RHI::FRHIBufferDesc>( InDesc.Creation ) )
    {
        bValidDescriptor = bValidDescriptor and std::get<RHI::FRHIBufferDesc>( InDesc.Creation ).Validate().HasValue();
    }
    else
    {
        /**
         * INFO: Otherwise, the resource descriptor must be a texture descriptor.
         */

        const RHI::FRHITextureDesc &Texture = std::get<RHI::FRHITextureDesc>( InDesc.Creation );
        bValidDescriptor                    = bValidDescriptor and Texture.Validate().HasValue();
        Range.MipCount                      = Texture.MipCount;
        Range.LayerCount                    = Texture.LayerCount;
    }

    if ( not bValidDescriptor )
    {
        return MakeCompileError( ERenderErrorCode::InvalidResourceDescriptor );
    }

    /**
     * INFO: Extract buffer information.
     */

    FRenderResource Resource;
    Resource.Desc  = InDesc;
    Resource.Range = Range;
    return AddResource( std::move( Resource ) );
}

/* */

Lumen::TExpected<Lumen::FRenderResourceHandle, Lumen::FRenderError>
Lumen::FRenderGraphBuilder::Import ( TSharedRef<RHI::IRHIBuffer> InBuffer, const FRenderImportedResourceDesc &InDesc ) noexcept
{
    LUMEN_TRY_EXPECT_ERROR( ValidateImportDesc( InDesc ) );

    FRenderResource Resource;
    Resource.Desc.Creation     = InBuffer->GetDesc();
    Resource.Desc.Requirements = InBuffer->GetRequirements();
    Resource.Binding.Resource  = TSharedPtr<RHI::IRHIBuffer>( InBuffer );
    ApplyImportBinding( Resource, InDesc );
    return AddResource( std::move( Resource ) );
}

/* */

Lumen::TExpected<Lumen::FRenderResourceHandle, Lumen::FRenderError>
Lumen::FRenderGraphBuilder::Import ( TSharedRef<RHI::IRHITexture> InTexture, const FRenderImportedResourceDesc &InDesc ) noexcept
{
    LUMEN_TRY_EXPECT_ERROR( ValidateImportDesc( InDesc ) );

    /**
     * INFO: Extract the texture descriptor and populate the imported resource, including its subresource range.
     */

    const RHI::FRHITextureDesc &Texture = InTexture->GetDesc();
    FRenderResource Resource;
    Resource.Desc.Creation     = Texture;
    Resource.Desc.Requirements = InTexture->GetRequirements();
    Resource.Binding.Resource  = TSharedPtr<RHI::IRHITexture>( InTexture );
    Resource.Range.MipCount    = Texture.MipCount;
    Resource.Range.LayerCount  = Texture.LayerCount;
    ApplyImportBinding( Resource, InDesc );
    return AddResource( std::move( Resource ) );
}

/* */

Lumen::FRenderExpected Lumen::FRenderGraphBuilder::ValidateImportDesc ( const FRenderImportedResourceDesc &InDesc ) noexcept
{
    if ( not IsDeclaredStateValid( InDesc.InitialState ) or not IsDeclaredStateValid( InDesc.FinalState ) or
         not IsQueueValid( InDesc.InitialQueue ) or not IsQueueValid( InDesc.FinalQueue ) )
    {
        return MakeCompileError( ERenderErrorCode::InvalidResourceDescriptor );
    }
    return {};
}

/* */

void Lumen::FRenderGraphBuilder::ApplyImportBinding ( FRenderResource &InOutResource,
                                                      const FRenderImportedResourceDesc &InDesc ) noexcept
{
    InOutResource.Binding.InitialState = InDesc.InitialState;
    InOutResource.Binding.FinalState   = InDesc.FinalState;
    InOutResource.Binding.InitialQueue = InDesc.InitialQueue;
    InOutResource.Binding.FinalQueue   = InDesc.FinalQueue;
    InOutResource.bImported            = true;
}

/* */

Lumen::TExpected<Lumen::FRenderPassHandle, Lumen::FRenderError>
Lumen::FRenderGraphBuilder::AddPass ( const FRenderPassDesc &InDesc ) noexcept
{
    if ( bCompiled )
    {
        return MakeCompileError( ERenderErrorCode::GraphAlreadyCompiled );
    }
    if ( not IsQueueValid( InDesc.Queue ) )
    {
        return MakeCompileError( ERenderErrorCode::InvalidQueue );
    }
    if ( Graph.Passes.size() >= Graph.Capacities.PassCount or Graph.Passes.size() >= InvalidRenderPassOrdinal )
    {
        return MakeCompileError( ERenderErrorCode::CapacityExceeded );
    }

    /**
     * INFO: Reserve capacity for the pass and add it to the graph.
     */

    FRenderPass Pass;
    Pass.Desc    = InDesc;
    Pass.Ordinal = static_cast<UInt32>( Graph.Passes.size() );
    Pass.Reads.reserve( Graph.Capacities.ReadCountPerPass );
    Pass.Writes.reserve( Graph.Capacities.WriteCountPerPass );
    Pass.Dependencies.reserve( Graph.Capacities.DependencyCountPerPass );
    Pass.Dependents.reserve( Graph.Capacities.DependencyCountPerPass );
    Graph.Passes.push_back( std::move( Pass ) );
    Graph.PassStates.push_back( FRenderGraph::FPassCompilerState{} );
    return FRenderPassHandle{ Graph.Passes.back().Ordinal };
}

/* */

Lumen::FRenderExpected Lumen::FRenderGraphBuilder::ValidatePass ( const FRenderPassHandle InPass ) const noexcept
{
    if ( bCompiled )
    {
        return MakeCompileError( ERenderErrorCode::GraphAlreadyCompiled );
    }
    if ( not InPass.IsValid() or InPass.Ordinal >= Graph.Passes.size() )
    {
        return MakeCompileError( ERenderErrorCode::InvalidPassHandle, InPass.Ordinal );
    }
    return {};
}

/* */

Lumen::FRenderExpected Lumen::FRenderGraphBuilder::ValidateResource ( const FRenderResourceHandle InResource ) const noexcept
{
    if ( bCompiled )
    {
        return MakeCompileError( ERenderErrorCode::GraphAlreadyCompiled );
    }
    if ( not InResource.IsValid() or InResource.Index >= Graph.Resources.size() or
         Graph.Resources.at( InResource.Index ).Handle != InResource )
    {
        return MakeCompileError( ERenderErrorCode::InvalidResourceHandle, InvalidRenderPassOrdinal, InResource.Index );
    }
    return {};
}

/* */

Lumen::FRenderExpected Lumen::FRenderGraphBuilder::AddAccess ( const FRenderPassHandle InPass,
                                                               const FRenderResourceHandle InResource,
                                                               const RHI::ERHIResourceState InState,
                                                               const Bool bWrite ) noexcept
{

    /**
     * INFO: Validate the pass and resource handles.
     */

    LUMEN_TRY_EXPECT_ERROR( ValidatePass( InPass ) );
    LUMEN_TRY_EXPECT_ERROR( ValidateResource( InResource ) );

    /**
     * INFO: Validate the declared resource state.
     */

    if ( not IsDeclaredStateValid( InState ) )
    {
        return MakeCompileError( ERenderErrorCode::InvalidState, InPass.Ordinal, InResource.Index );
    }

    /**
     * INFO: Check for duplicate resource accesses on the pass.
     */

    FRenderPass &Pass = Graph.Passes.at( InPass.Ordinal );
    LUMEN_TRY_EXPECT_ERROR( CheckNoDuplicateAccess( Pass, InResource, bWrite ) );

    /**
     * INFO: Check that the declared per-pass access capacity has not been exceeded.
     */

    TVector<FRenderResourceAccess> &Accesses = bWrite ? Pass.Writes : Pass.Reads;
    const USize Capacity                     = bWrite ? Graph.Capacities.WriteCountPerPass : Graph.Capacities.ReadCountPerPass;
    if ( Accesses.size() >= Capacity )
    {
        return MakeCompileError( ERenderErrorCode::CapacityExceeded, InPass.Ordinal, InResource.Index );
    }

    /**
     * INFO: Record the resource access on the pass.
     */

    Accesses.push_back( { .Resource = InResource, .State = InState } );
    return {};
}

Lumen::FRenderExpected Lumen::FRenderGraphBuilder::CheckNoDuplicateAccess ( const FRenderPass &InPass,
                                                                            const FRenderResourceHandle InResource,
                                                                            const Bool bWrite ) const noexcept
{
    const auto ReferencesResource = [InResource] ( const FRenderResourceAccess &InAccess ) noexcept
    {
        return InAccess.Resource == InResource;
    };

    /**
     * INFO: Reject the access if the resource is already declared as a read by the pass.
     */

    if ( Algo::AnyOf( InPass.Reads, ReferencesResource ) )
    {
        return MakeCompileError( ERenderErrorCode::InvalidAccess, InPass.Ordinal, InResource.Index );
    }

    /**
     * INFO: Reject the access if the resource is already declared as a write by the pass.
     */

    if ( Algo::AnyOf( InPass.Writes, ReferencesResource ) )
    {
        return MakeCompileError( bWrite ? ERenderErrorCode::AmbiguousWrite : ERenderErrorCode::InvalidAccess, InPass.Ordinal,
                                 InResource.Index );
    }
    return {};
}

/* */

Lumen::FRenderExpected Lumen::FRenderGraphBuilder::Read ( const FRenderPassHandle InPass,
                                                          const FRenderResourceHandle InResource,
                                                          const RHI::ERHIResourceState InState ) noexcept
{
    return AddAccess( InPass, InResource, InState, false );
}

/* */

Lumen::FRenderExpected Lumen::FRenderGraphBuilder::Write ( const FRenderPassHandle InPass,
                                                           const FRenderResourceHandle InResource,
                                                           const RHI::ERHIResourceState InState ) noexcept
{
    return AddAccess( InPass, InResource, InState, true );
}

/* */

Lumen::FRenderExpected Lumen::FRenderGraphBuilder::AddDependency ( const FRenderPassHandle InBefore,
                                                                   const FRenderPassHandle InAfter ) noexcept
{
    /**
     * INFO: Validate the pass handles.
     */

    LUMEN_TRY_EXPECT_ERROR( ValidatePass( InBefore ) );
    LUMEN_TRY_EXPECT_ERROR( ValidatePass( InAfter ) );
    if ( InBefore.Ordinal == InAfter.Ordinal )
    {
        return MakeCompileError( ERenderErrorCode::DependencyCycle, InBefore.Ordinal, InvalidRenderResourceIndex,
                                 InAfter.Ordinal );
    }

    /**
     * INFO: Check for a dependency cycle and capacity exceeded.
     */

    FRenderPass &Before = Graph.Passes.at( InBefore.Ordinal );
    FRenderPass &After  = Graph.Passes.at( InAfter.Ordinal );
    if ( Algo::Find( Before.Dependents, InAfter.Ordinal ) != nullptr )
    {
        return {};
    }

    /**
     * INFO: Add the dependency to the pass descriptors and check for capacity exceeded.
     */

    if ( Before.Dependents.size() >= Graph.Capacities.DependencyCountPerPass or
         After.Dependencies.size() >= Graph.Capacities.DependencyCountPerPass )
    {
        return MakeCompileError( ERenderErrorCode::CapacityExceeded, InBefore.Ordinal, InvalidRenderResourceIndex,
                                 InAfter.Ordinal );
    }

    Before.Dependents.push_back( InAfter.Ordinal );
    After.Dependencies.push_back( InBefore.Ordinal );
    return {};
}

/* */

Lumen::FRenderExpected Lumen::FRenderGraphBuilder::Export ( const FRenderResourceHandle InResource ) noexcept
{
    LUMEN_TRY_EXPECT_ERROR( ValidateResource( InResource ) );
    Graph.Resources.at( InResource.Index ).bExported = true;
    return {};
}

/* */

Lumen::TExpected<Lumen::FCompiledRenderGraph, Lumen::FRenderError> Lumen::FRenderGraphBuilder::Compile () && noexcept
{
    if ( bCompiled )
    {
        return MakeCompileError( ERenderErrorCode::GraphAlreadyCompiled );
    }
    bCompiled = true;
    return FRenderGraphCompiler::Compile( std::move( Graph ) );
}

/* */

void Lumen::FRenderGraphBuilder::Reset () noexcept
{
    Graph.Reset();
    bCompiled = false;
}

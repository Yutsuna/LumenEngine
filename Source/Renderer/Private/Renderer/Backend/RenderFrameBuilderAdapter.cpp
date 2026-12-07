/**
 * @file RenderFrameBuilderAdapter.cpp
 * @brief Implements the render frame builder adapter.
 */

#include <Renderer/Backend/RenderBackendError.hpp>
#include <Renderer/Backend/RenderCompilerAdapter.hpp>
#include <Renderer/Backend/RenderFrameBuilderAdapter.hpp>
#include <Renderer/Graph/CompiledRenderGraph.hpp>
#include <Renderer/Graph/RenderGraphContext.hpp>

#include <Algo/ForEach.hpp>

/**
 * Public
 */

Lumen::FRenderFrameBuilderAdapter::FRenderFrameBuilderAdapter ( FRenderFeatureHost &InHost,
                                                                const FRenderFrameCapacities &InCapacities ) noexcept
    : Host( InHost )
{
    Graph.Emplace( FRenderGraphCapacities{ .PassCount              = InCapacities.PassCount,
                                           .ResourceCount          = InCapacities.ResourceCount,
                                           .ReadCountPerPass       = InCapacities.ReadCountPerPass,
                                           .WriteCountPerPass      = InCapacities.WriteCountPerPass,
                                           .DependencyCountPerPass = InCapacities.DependencyCountPerPass,
                                           .TransitionCount        = InCapacities.TransitionCount } );
}

/* */

void Lumen::FRenderFrameBuilderAdapter::Reset () noexcept
{
    Graph->Reset();
    Target.Reset();
    Imports.clear();
}

/* */

Lumen::TRenderExtensionExpected<Lumen::FRenderFrameResourceHandle>
Lumen::FRenderFrameBuilderAdapter::Import ( const FRenderTextureRef &InTexture ) noexcept
{
    /**
     * INFO: Gets the opaque texture object and imports it into the render graph.
     */

    FRenderTextureObject *const Object = AsOpaque<FRenderTextureObject>( InTexture );
    if ( Object == nullptr )
    {
        return MakeUnexpected( FeatureError( "Invalid imported texture." ) );
    }

    /**
     * INFO: Imports the texture into the render graph.
     */

    const RHI::ERHIResourceState Final =
        Object == Target.Get() ? RHI::ERHIResourceState::Present : RHI::ERHIResourceState::ShaderResource;
    const FRenderImportedResourceDesc Desc{
        .InitialState = Object->CommittedState,
        .FinalState   = Final,
        .InitialQueue = RHI::ERHIQueueType::Graphics,
        .FinalQueue   = RHI::ERHIQueueType::Graphics,
    };

    TExpected<FRenderResourceHandle, FRenderError> Result = Graph->Import( Object->Texture, Desc );
    if ( not Result )
    {
        return MakeUnexpected( FeatureError( "Render graph rejected a texture import." ) );
    }

    Imports.push_back( StaticCastSharedPtr<FRenderTextureObject>( InTexture ) );

    const FRenderFrameResourceHandle Handle{ .Index = Result->Index, .Generation = Result->Generation };
    return TRenderExtensionExpected<FRenderFrameResourceHandle>{ Handle };
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderFrameBuilderAdapter::SetTarget ( const FRenderTextureRef &InTexture ) noexcept
{
    Target = StaticCastSharedPtr<FRenderTextureObject>( InTexture );
    return Target.IsValid() ? FRenderExtensionExpected{} : MakeUnexpected( FeatureError( "Invalid target texture." ) );
}

/* */

Lumen::TRenderExtensionExpected<Lumen::FRenderFramePassHandle>
Lumen::FRenderFrameBuilderAdapter::AddPass ( const Bool bHasSideEffects ) noexcept
{

    /**
     * INFO: Build the render pass desc
     */

    const FRenderPassDesc Desc = {
        .Queue           = RHI::ERHIQueueType::Graphics,
        .bHasSideEffects = bHasSideEffects,
    };

    /**
     * INFO: Adds a pass to the render graph.
     */

    TExpected<FRenderPassHandle, FRenderError> Result = Graph->AddPass( Desc );
    if ( not Result )
    {
        return MakeUnexpected( FeatureError( "Render graph rejected a pass." ) );
    }
    return TRenderExtensionExpected<FRenderFramePassHandle>{ FRenderFramePassHandle{ .Ordinal = Result->Ordinal } };
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderFrameBuilderAdapter::Read ( const FRenderFramePassHandle InPass,
                                                                          const FRenderFrameResourceHandle InResource ) noexcept
{
    const FRenderPassHandle RenderPassHandle   = { .Ordinal = InPass.Ordinal };
    const FRenderResourceHandle ResourceHandle = { .Index = InResource.Index, .Generation = InResource.Generation };

    const FRenderExpected Result = Graph->Read( RenderPassHandle, ResourceHandle, RHI::ERHIResourceState::ShaderResource );

    return Result ? FRenderExtensionExpected{} : MakeUnexpected( FeatureError( "Render graph rejected a read." ) );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderFrameBuilderAdapter::Write ( const FRenderFramePassHandle InPass,
                                                                           const FRenderFrameResourceHandle InResource ) noexcept
{
    const FRenderPassHandle RenderPassHandle   = { .Ordinal = InPass.Ordinal };
    const FRenderResourceHandle ResourceHandle = { .Index = InResource.Index, .Generation = InResource.Generation };

    const FRenderExpected Result = Graph->Write( RenderPassHandle, ResourceHandle, RHI::ERHIResourceState::RenderTarget );
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( FeatureError( "Render graph rejected a write." ) );
}

/* */

Lumen::TUniquePtr<Lumen::IRenderCompiledFrame> Lumen::FRenderFrameBuilderAdapter::Compile () noexcept
{

    /**
     * INFO: Compile the render graph into a compiled frame.
     */

    TExpected<FCompiledRenderGraph, FRenderError> Compiled = std::move( *Graph ).Compile();
    if ( not Compiled )
    {
        return nullptr;
    }

    /**
     * INFO: Extract transitions from the compiled frame and create a compiled frame adapter.
     */

    TVector<FRenderTransition> Transitions;
    Algo::ForEach( Compiled->GetTransitions(), [&Transitions] ( const FRenderTransition &Transition )
    {
        Transitions.push_back( Transition );
    } );
    return MakeUnique<FRenderCompiledFrameAdapter>( Host, Imports, Transitions, FRenderGraphContext( std::move( *Compiled ) ) );
}

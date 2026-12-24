/**
 * @file RenderFrameBuilderAdapter.cpp
 * @brief Implements the render frame builder adapter.
 */

#include <Renderer/Backend/RenderBackendError.hpp>
#include <Renderer/Backend/RenderCompilerAdapter.hpp>
#include <Renderer/Backend/RenderFrameBuilderAdapter.hpp>
#include <Renderer/Backend/RenderRHIConversion.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Graph/CompiledRenderGraph.hpp>
#include <Renderer/Graph/RenderGraphContext.hpp>

#include <Algo/ForEach.hpp>
#include <Logging/Logger.hpp>

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogRenderFrameBuilder, "RenderFrameBuilder" );

} // namespace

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
        return MakeUnexpected(
            FRenderExtensionError{ .Code = ERenderExtensionErrorCode::InvalidDesc, .Message = "Invalid imported texture." } );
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

    LUMEN_EXPECT( Imported, Graph->Import( Object->Texture, Desc ) );

    Imports.emplace_back( StaticCastSharedPtr<FRenderTextureObject>( InTexture ), Final );

    return TRenderExtensionExpected<FRenderFrameResourceHandle>{ Imported };
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderFrameBuilderAdapter::SetTarget ( const FRenderTextureRef &InTexture ) noexcept
{
    Target = StaticCastSharedPtr<FRenderTextureObject>( InTexture );
    return Target.IsValid() ? FRenderExtensionExpected{}
                            : MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                                                     .Message = "Invalid target texture." } );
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

    LUMEN_EXPECT( PassHandle, Graph->AddPass( Desc ) );
    return TRenderExtensionExpected<FRenderFramePassHandle>{ FRenderFramePassHandle{ .Ordinal = PassHandle.Ordinal } };
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderFrameBuilderAdapter::Read ( const FRenderFramePassHandle InPass,
                                                                          const FRenderFrameResourceHandle InResource,
                                                                          const ERenderResourceState InState ) noexcept
{
    if ( InState != ERenderResourceState::ShaderResource and InState != ERenderResourceState::DepthRead ) [[unlikely]]
    {
        return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                                      .Message = "A pass reads a texture as ShaderResource or DepthRead." } );
    }
    LUMEN_EXPECT( State, ToRHI( InState ) );
    LUMEN_TRY( Graph->Read( { .Ordinal = InPass.Ordinal }, InResource, State ) );
    return {};
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderFrameBuilderAdapter::Write ( const FRenderFramePassHandle InPass,
                                                                           const FRenderFrameResourceHandle InResource,
                                                                           const ERenderResourceState InState ) noexcept
{
    if ( InState != ERenderResourceState::RenderTarget and InState != ERenderResourceState::DepthWrite ) [[unlikely]]
    {
        return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                                      .Message = "A pass writes a texture as RenderTarget or DepthWrite." } );
    }
    LUMEN_EXPECT( State, ToRHI( InState ) );
    LUMEN_TRY( Graph->Write( { .Ordinal = InPass.Ordinal }, InResource, State ) );
    return {};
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
        LUMEN_LOG_ERROR( LogRenderFrameBuilder, "Render graph compilation failed: {}",
                         Internal::RenderErrorMessage( Compiled.Error() ) );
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

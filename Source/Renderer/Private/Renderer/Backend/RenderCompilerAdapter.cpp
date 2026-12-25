/**
 * @file RenderCompileAdapter.cpp
 * @brief Implementation of the render compiler adapter.
 */

#include <Renderer/Backend/RenderBackendError.hpp>
#include <Renderer/Backend/RenderCompilerAdapter.hpp>
#include <Renderer/Backend/RenderFeatureHost.hpp>
#include <Renderer/Backend/RenderPassEncoderAdapter.hpp>
#include <Renderer/Backend/RenderRHIConversion.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RenderFrameInput.hpp>

#include <Algo/ForEach.hpp>

/**
 * Private
 */

namespace
{

/** @brief Describes the depth attachment of a pass that draws over InTargetExtent. */
[[nodiscard]] Lumen::TRenderExtensionExpected<Lumen::RHI::FRHIRenderingAttachment>
MakeDepthAttachment ( const Lumen::FRenderDepthAttachment &InDepth, const Lumen::FRenderExtent3D &InTargetExtent ) noexcept
{
    using namespace Lumen;

    const FRenderTextureViewObject *const DepthView = AsOpaque<FRenderTextureViewObject>( InDepth.View );
    if ( DepthView == nullptr ) [[unlikely]]
    {
        return MakeUnexpected( RecordError( "Unsupported depth view." ) );
    }

    /**
     * INFO: A smaller depth texture would crop the pass without a word on some devices, and is invalid on others.
     */

    const RHI::FRHIExtent3D &Extent = DepthView->View->GetTexture()->GetDesc().Extent;
    if ( Extent.Width < InTargetExtent.Width or Extent.Height < InTargetExtent.Height ) [[unlikely]]
    {
        return MakeUnexpected( RecordError( "The depth texture is smaller than the target of the pass." ) );
    }

    RHI::FRHIRenderingAttachment Attachment;
    Attachment.View = DepthView->View;
    LUMEN_EXPECT_INTO( Attachment.LoadOp, ToRHI( InDepth.LoadOp ) );
    LUMEN_EXPECT_INTO( Attachment.StoreOp, ToRHI( InDepth.StoreOp ) );
    Attachment.ClearValue = RHI::FRHIDepthStencilClearValue{ .Depth = InDepth.ClearDepth };
    return Attachment;
}

} // namespace

/**
 * Public
 */

Lumen::FRenderCompiledFrameAdapter::FRenderCompiledFrameAdapter ( FRenderFeatureHost &InHost,
                                                                  TVector<FRenderPendingState> InImports,
                                                                  const TSpan<const FRenderTransition> InTransitions,
                                                                  FRenderGraphContext &&InContext ) noexcept
    : Host( InHost ), Imports( std::move( InImports ) ), Context( std::move( InContext ) )
{
    Algo::ForEach( InTransitions, [&] ( const FRenderTransition &Transition )
    {
        Transitions.push_back( Transition );
    } );
}

/* */

Lumen::FRenderExtensionExpected
Lumen::FRenderCompiledFrameAdapter::RecordPass ( IRenderPassEncoder &InEncoder,
                                                 const UInt32 InPassOrdinal,
                                                 const FRenderPipelineRef &InPipeline,
                                                 const TOptional<FRenderBindingSetRef> &InBindingSet,
                                                 const FRenderTextureViewRef &InTargetView,
                                                 const FRenderExtent3D &InTargetExtent,
                                                 const TSpan<const Byte> InConstants ) noexcept
{
    /**
     * INFO: Set pipeline, then the binding set only when the caller supplied one. An empty optional on a
     *       pipeline whose layout declares binding sets fails instead of drawing with a stale or absent set.
     */

    const FRenderPassBody Body = [&] ( IRenderPassEncoder &InScopedEncoder ) noexcept -> FRenderExtensionExpected
    {
        const FRenderPipelineObject *const PipelineObject = AsOpaque<FRenderPipelineObject>( InPipeline );
        if ( PipelineObject != nullptr and not InBindingSet and PipelineObject->BindingLayoutCount > 0ULL ) [[unlikely]]
        {
            return MakeUnexpected( RecordError( "Pass pipeline declares binding sets but no binding set was supplied." ) );
        }
        LUMEN_TRY( InScopedEncoder.SetPipeline( InPipeline ) );
        if ( InBindingSet )
        {
            LUMEN_TRY( InScopedEncoder.BindSet( 0U, *InBindingSet ) );
        }
        LUMEN_TRY( InScopedEncoder.SetConstants( ERenderShaderStage::Pixel, 0U, InConstants ) );
        LUMEN_TRY( InScopedEncoder.Draw( 3U ) );
        return {};
    };
    return RecordPassScope( InEncoder, InPassOrdinal, InTargetView, InTargetExtent, ERenderLoadOp::Clear, Body, {} );
}

/* */

Lumen::FRenderExtensionExpected
Lumen::FRenderCompiledFrameAdapter::RecordPassScope ( IRenderPassEncoder &InEncoder,
                                                      const UInt32 InPassOrdinal,
                                                      const FRenderTextureViewRef &InTargetView,
                                                      const FRenderExtent3D &InTargetExtent,
                                                      const ERenderLoadOp InLoadOp,
                                                      const FRenderPassBody &InBody,
                                                      const TOptional<FRenderDepthAttachment> &InDepth ) noexcept
{
    FRenderPassEncoderAdapter *const Adapter               = dynamic_cast<FRenderPassEncoderAdapter *>( &InEncoder );
    const FRenderTextureViewObject *const TargetViewObject = AsOpaque<FRenderTextureViewObject>( InTargetView );

    /**
     * INFO: Validate the pass encoder and target view.
     */

    if ( Adapter == nullptr or TargetViewObject == nullptr ) [[unlikely]]
    {
        return MakeUnexpected( RecordError( "Unsupported pass encoder or target view." ) );
    }
    RHI::IRHICommandList &CommandList = Adapter->GetCommandList();

    /**
     * INFO: Describe the attachments first: a refused one leaves the command list untouched.
     */

    RHI::FRHIRenderingDesc RenderingDesc;
    SetRenderingTarget( RenderingDesc, TargetViewObject->View,
                        { InTargetExtent.Width, InTargetExtent.Height, InTargetExtent.Depth },
                        { .Color = { 0.0F, 0.0F, 0.0F, 1.0F } } );
    LUMEN_EXPECT_INTO( RenderingDesc.ColorAttachments.front().LoadOp, ToRHI( InLoadOp ) );
    if ( InDepth )
    {
        LUMEN_EXPECT_INTO( RenderingDesc.DepthStencilAttachment, MakeDepthAttachment( *InDepth, InTargetExtent ) );
    }

    /**
     * INFO: Record pre-pass transitions.
     */

    LUMEN_TRY( RecordTransitions( CommandList, ERenderTransitionRecordPoint::BeforePass, InPassOrdinal ) );

    /**
     * INFO: Begin rendering.
     */

    const RHI::FRHIExpected BeginResult = CommandList.BeginRendering( RenderingDesc );
    if ( not BeginResult ) [[unlikely]]
    {
        return MakeUnexpected( RecordError( BeginResult.Error() ) );
    }

    /**
     * INFO: The body issues the draws; a failing body still closes the scope so the command list stays valid.
     */

    const FRenderExtensionExpected BodyResult = InBody( *Adapter );
    const RHI::FRHIExpected EndResult         = CommandList.EndRendering();
    LUMEN_TRY( BodyResult );
    if ( not EndResult ) [[unlikely]]
    {
        return MakeUnexpected( RecordError( EndResult.Error() ) );
    }
    LUMEN_TRY( RecordTransitions( CommandList, ERenderTransitionRecordPoint::AfterPass, InPassOrdinal ) );

    /**
     * INFO: The next frame starts from the states this graph ends in.
     */

    Algo::ForEach( Imports, [&] ( const FRenderPendingState &Import )
    {
        Host.QueueState( Import.Texture, Import.State );
    } );

    return {};
}

/**
 * Private
 */

Lumen::FRenderExtensionExpected Lumen::FRenderCompiledFrameAdapter::RecordTransitions (
    RHI::IRHICommandList &InCommandList, const ERenderTransitionRecordPoint InPoint, const UInt32 InPassOrdinal ) noexcept
{
    for ( USize Index = 0U; Index < Transitions.size(); ++Index )
    {
        FRenderTransition Transition = Transitions.at( Index );

        /**
         * INFO: Skip transitions that do not match the record point or pass ordinal.
         */

        if ( Transition.RecordPoint != InPoint or Transition.RecordPassOrdinal != InPassOrdinal )
        {
            continue;
        }

        /**
         * INFO: Resolve the transition and apply it to the command list.
         */

        TExpected<RHI::FRHITransition, FRenderError> Resolved = Context.ResolveTransition( Index );
        if ( not Resolved )
        {
            return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::RecordFailed,
                                                          .Message = Internal::RenderErrorMessage( Resolved.Error() ) } );
        }

        /**
         * INFO: Apply the resolved transition to the command list.
         */

        const RHI::FRHITransition &Values = *Resolved;
        RHI::FRHIExpected Transitioned    = InCommandList.Transition( TSpan<const RHI::FRHITransition>( &Values, 1U ) );
        if ( not Transitioned )
        {
            return MakeUnexpected( RecordError( std::move( Transitioned ).Error() ) );
        }
    }
    return {};
}

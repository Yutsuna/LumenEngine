/**
 * @file RenderCompileAdapter.cpp
 * @brief Implementation of the render compiler adapter.
 */

#include <Renderer/Backend/RenderBackendError.hpp>
#include <Renderer/Backend/RenderCompilerAdapter.hpp>
#include <Renderer/Backend/RenderFeatureHost.hpp>
#include <Renderer/Backend/RenderPassEncoderAdapter.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>

#include <Algo/ForEach.hpp>

/**
 * Public
 */

Lumen::FRenderCompiledFrameAdapter::FRenderCompiledFrameAdapter ( FRenderFeatureHost &InHost,
                                                                  TVector<TSharedPtr<FRenderTextureObject>> InImports,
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
    return RecordPassScope( InEncoder, InPassOrdinal, InTargetView, InTargetExtent, ERenderLoadOp::Clear, Body );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderCompiledFrameAdapter::RecordPassScope ( IRenderPassEncoder &InEncoder,
                                                                                      const UInt32 InPassOrdinal,
                                                                                      const FRenderTextureViewRef &InTargetView,
                                                                                      const FRenderExtent3D &InTargetExtent,
                                                                                      const ERenderLoadOp InLoadOp,
                                                                                      const FRenderPassBody &InBody ) noexcept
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
     * INFO: Record pre-pass transitions.
     */

    LUMEN_TRY( RecordTransitions( CommandList, ERenderTransitionRecordPoint::BeforePass, InPassOrdinal ) );

    /**
     * INFO: Begin rendering.
     */

    RHI::FRHIRenderingDesc RenderingDesc;
    RenderingDesc.Area = RHI::FRHIRect2D{ 0, 0, InTargetExtent.Width, InTargetExtent.Height };
    RHI::FRHIRenderingAttachment Attachment;
    Attachment.View       = TargetViewObject->View;
    Attachment.LoadOp     = InLoadOp == ERenderLoadOp::Load ? RHI::ERHIRenderingLoadOp::Load : RHI::ERHIRenderingLoadOp::Clear;
    Attachment.StoreOp    = RHI::ERHIRenderingStoreOp::Store;
    Attachment.ClearValue = RHI::FRHIColorClearValue{ .Color = { 0.0F, 0.0F, 0.0F, 1.0F } };
    RenderingDesc.ColorAttachments.push_back( Attachment );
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
     * INFO: Queue texture state transitions.
     */

    Algo::ForEach( Imports, [&] ( const TSharedPtr<FRenderTextureObject> &Texture )
    {
        const Bool bIsTarget               = Texture == TargetViewObject->Texture;
        const RHI::ERHIResourceState Final = bIsTarget ? RHI::ERHIResourceState::Present : RHI::ERHIResourceState::ShaderResource;

        Host.QueueState( Texture, Final );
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

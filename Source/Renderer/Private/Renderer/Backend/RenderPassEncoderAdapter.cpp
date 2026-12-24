/**
 * @file RenderPassEncoderAdapter.cpp
 * @brief Implementation of the FRenderPassEncoderAdapter class.
 */

#include <Renderer/Backend/RenderBackendError.hpp>
#include <Renderer/Backend/RenderFeatureHost.hpp>
#include <Renderer/Backend/RenderPassEncoderAdapter.hpp>
#include <Renderer/Backend/RenderRHIConversion.hpp>

/**
 * Public
 */

Lumen::FRenderPassEncoderAdapter::FRenderPassEncoderAdapter ( RHI::IRHICommandList &InCommandList ) noexcept
    : CommandList( InCommandList )
{
    /* */
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderPassEncoderAdapter::SetPipeline ( const FRenderPipelineRef &InPipeline ) noexcept
{
    const FRenderPipelineObject *const Object = AsOpaque<FRenderPipelineObject>( InPipeline );
    if ( Object == nullptr )
    {
        return MakeUnexpected( RecordError( "Invalid pipeline in pass encoder." ) );
    }

    const RHI::FRHIExpected Result = CommandList.SetPipeline( Object->Pipeline );
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( RecordError( Result.Error() ) );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderPassEncoderAdapter::BindSet ( const UInt32 InSlot,
                                                                            const FRenderBindingSetRef &InSet ) noexcept
{
    const FRenderBindingSetObject *const Object = AsOpaque<FRenderBindingSetObject>( InSet );
    if ( Object == nullptr )
    {
        return MakeUnexpected( RecordError( "Invalid binding set in pass encoder." ) );
    }

    const RHI::FRHIExpected Result = CommandList.SetBindingSet( InSlot, Object->Set );
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( RecordError( Result.Error() ) );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderPassEncoderAdapter::SetConstants ( const ERenderShaderStage InStage,
                                                                                 const UInt32 InOffset,
                                                                                 const TSpan<const Byte> InConstants ) noexcept
{
    LUMEN_EXPECT( Stage, ToRHI( InStage ) );
    const RHI::FRHIExpected Result = CommandList.SetInlineConstants( Stage, InOffset, InConstants );
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( RecordError( Result.Error() ) );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderPassEncoderAdapter::Draw ( const UInt32 InVertexCount,
                                                                         const UInt32 InInstanceCount ) noexcept
{
    const RHI::FRHIExpected Result = CommandList.Draw( { .VertexCount = InVertexCount, .InstanceCount = InInstanceCount } );
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( RecordError( Result.Error() ) );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderPassEncoderAdapter::SetVertexBuffer ( const FRenderBufferRef &InBuffer,
                                                                                    const USize InOffset,
                                                                                    const ERenderVertexInputRate InRate ) noexcept
{
    const FRenderBufferObject *const Object = AsOpaque<FRenderBufferObject>( InBuffer );
    if ( Object == nullptr )
    {
        return MakeUnexpected( RecordError( "Invalid vertex buffer in pass encoder." ) );
    }

    LUMEN_EXPECT( Slot, GetVertexBufferSlot( InRate ) );
    const RHI::FRHIExpected Result = CommandList.SetVertexBuffer( Slot, Object->Buffer, static_cast<UInt64>( InOffset ) );
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( RecordError( Result.Error() ) );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderPassEncoderAdapter::SetIndexBuffer ( const FRenderBufferRef &InBuffer,
                                                                                   const USize InOffset ) noexcept
{
    const FRenderBufferObject *const Object = AsOpaque<FRenderBufferObject>( InBuffer );
    if ( Object == nullptr )
    {
        return MakeUnexpected( RecordError( "Invalid index buffer in pass encoder." ) );
    }

    const RHI::FRHIExpected Result =
        CommandList.SetIndexBuffer( Object->Buffer, static_cast<UInt64>( InOffset ), RHI::ERHIIndexFormat::Index32 );
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( RecordError( Result.Error() ) );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderPassEncoderAdapter::SetScissor ( const FRenderRect2D &InRect ) noexcept
{
    if ( not InRect.IsValid() ) [[unlikely]]
    {
        return MakeUnexpected( RecordError( "Invalid scissor in pass encoder." ) );
    }

    const RHI::FRHIExpected Result = CommandList.SetScissor( RHI::FRHIRect2D{ InRect.X, InRect.Y, InRect.Width, InRect.Height } );
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( RecordError( Result.Error() ) );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderPassEncoderAdapter::DrawIndexed ( const UInt32 InIndexCount,
                                                                                const UInt32 InFirstIndex,
                                                                                const Int32 InVertexOffset,
                                                                                const UInt32 InInstanceCount ) noexcept
{
    const RHI::FRHIExpected Result = CommandList.DrawIndexed( { .IndexCount    = InIndexCount,
                                                                .InstanceCount = InInstanceCount,
                                                                .FirstIndex    = InFirstIndex,
                                                                .VertexOffset  = InVertexOffset } );
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( RecordError( Result.Error() ) );
}

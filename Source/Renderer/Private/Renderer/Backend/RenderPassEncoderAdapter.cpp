/**
 * @file RenderPassEncoderAdapter.cpp
 * @brief Implementation of the FRenderPassEncoderAdapter class.
 */

#include <Renderer/Backend/RenderBackendError.hpp>
#include <Renderer/Backend/RenderFeatureHost.hpp>
#include <Renderer/Backend/RenderPassEncoderAdapter.hpp>

/**
 * Private
 */

namespace
{

/* */

inline Lumen::RHI::ERHIShaderStage ToRHIShaderStage ( const Lumen::ERenderShaderStage InStage ) noexcept
{
    using namespace Lumen;
    switch ( InStage )
    {
    case ERenderShaderStage::Vertex:
        return RHI::ERHIShaderStage::Vertex;
    case ERenderShaderStage::Pixel:
        return RHI::ERHIShaderStage::Pixel;
    case ERenderShaderStage::Compute:
        return RHI::ERHIShaderStage::Compute;
    case ERenderShaderStage::AllGraphics:
    default:
        return RHI::ERHIShaderStage::AllGraphics;
    }
}

} // namespace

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
    const RHI::FRHIExpected Result = CommandList.SetInlineConstants( ToRHIShaderStage( InStage ), InOffset, InConstants );
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( RecordError( Result.Error() ) );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderPassEncoderAdapter::Draw ( const UInt32 InVertexCount ) noexcept
{
    const RHI::FRHIExpected Result = CommandList.Draw( { .VertexCount = InVertexCount } );
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( RecordError( Result.Error() ) );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderPassEncoderAdapter::SetVertexBuffer ( const FRenderBufferRef &InBuffer,
                                                                                    const USize InOffset ) noexcept
{
    const FRenderBufferObject *const Object = AsOpaque<FRenderBufferObject>( InBuffer );
    if ( Object == nullptr )
    {
        return MakeUnexpected( RecordError( "Invalid vertex buffer in pass encoder." ) );
    }

    const RHI::FRHIExpected Result = CommandList.SetVertexBuffer( 0U, Object->Buffer, static_cast<UInt64>( InOffset ) );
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
                                                                                const Int32 InVertexOffset ) noexcept
{
    const RHI::FRHIExpected Result =
        CommandList.DrawIndexed( { .IndexCount = InIndexCount, .FirstIndex = InFirstIndex, .VertexOffset = InVertexOffset } );
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( RecordError( Result.Error() ) );
}

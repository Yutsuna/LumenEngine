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
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( RecordError( Result.Error().Message ) );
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
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( RecordError( Result.Error().Message ) );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderPassEncoderAdapter::SetConstants ( const ERenderShaderStage InStage,
                                                                                 const UInt32 InOffset,
                                                                                 const TSpan<const Byte> InConstants ) noexcept
{
    const RHI::FRHIExpected Result = CommandList.SetInlineConstants( ToRHIShaderStage( InStage ), InOffset, InConstants );
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( RecordError( Result.Error().Message ) );
}

/* */

Lumen::FRenderExtensionExpected Lumen::FRenderPassEncoderAdapter::Draw ( const UInt32 InVertexCount ) noexcept
{
    const RHI::FRHIExpected Result = CommandList.Draw( { .VertexCount = InVertexCount } );
    return Result ? FRenderExtensionExpected{} : MakeUnexpected( RecordError( Result.Error().Message ) );
}

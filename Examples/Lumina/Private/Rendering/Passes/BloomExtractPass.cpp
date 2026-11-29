/**
 * @file BloomExtractPass.cpp
 * @brief Implements the Lumina bloom extraction pass recorder.
 */

#include <Rendering/Passes/BloomExtractPass.hpp>

/**
 * Public
 */

Lumen::FRenderExtensionExpected Lumen::FBloomExtractPass::Record ( IRenderCompiledFrame &InFrame,
                                                                   IRenderPassEncoder &InEncoder,
                                                                   const UInt32 InOrdinal,
                                                                   const FRenderPipelineRef &InPipeline,
                                                                   const FRenderBindingSetRef &InBindingSet,
                                                                   const FRenderTextureViewRef &InTargetView,
                                                                   const FRenderExtent3D &InExtent,
                                                                   const FPostProcessConstants &InConstants ) noexcept
{
    return InFrame.RecordPass( InEncoder, InOrdinal, InPipeline, InBindingSet, InTargetView, InExtent,
                               TSpan<const Byte>( reinterpret_cast<const Byte *>( &InConstants ), sizeof( InConstants ) ) );
}

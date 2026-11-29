/**
 * @file BloomBlurPass.cpp
 * @brief Implements the Lumina separable bloom blur pass recorder.
 */

#include <Rendering/Passes/BloomBlurPass.hpp>

/**
 * Public
 */

Lumen::FRenderExtensionExpected Lumen::FBloomBlurPass::Record ( IRenderCompiledFrame &InFrame,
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

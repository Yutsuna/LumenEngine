/**
 * @file PathTracePass.cpp
 * @brief Implements the Lumina path-tracing pass recorder.
 */

#include <Rendering/Passes/PathTracePass.hpp>

/**
 * Public
 */

Lumen::FRenderExtensionExpected Lumen::FPathTracePass::Record ( IRenderCompiledFrame &InFrame,
                                                                IRenderPassEncoder &InEncoder,
                                                                const UInt32 InOrdinal,
                                                                const FRenderPipelineRef &InPipeline,
                                                                const FRenderBindingSetRef &InBindingSet,
                                                                const FRenderTextureViewRef &InTargetView,
                                                                const FRenderExtent3D &InExtent,
                                                                const FPathTraceConstants &InConstants ) noexcept
{
    return InFrame.RecordPass( InEncoder, InOrdinal, InPipeline, InBindingSet, InTargetView, InExtent,
                               TSpan<const Byte>( reinterpret_cast<const Byte *>( &InConstants ), sizeof( InConstants ) ) );
}

/**
 * @file PathTracePass.hpp
 * @brief First Lumina pass: accumulation of one path-traced sample.
 */

#pragma once

#include <Execution/RenderFrameBuilder.hpp>
#include <Rendering/CameraAccumulationState.hpp>

namespace Lumen
{

/**
 * @struct FPathTracePass
 * @brief Records the fullscreen path-tracing draw into the accumulation target.
 */
struct FPathTracePass final
{
    [[nodiscard]] static FRenderExtensionExpected Record ( IRenderCompiledFrame &InFrame,
                                                           IRenderPassEncoder &InEncoder,
                                                           UInt32 InOrdinal,
                                                           const FRenderPipelineRef &InPipeline,
                                                           const FRenderBindingSetRef &InBindingSet,
                                                           const FRenderTextureViewRef &InTargetView,
                                                           const FRenderExtent3D &InExtent,
                                                           const FPathTraceConstants &InConstants ) noexcept;
};

} // namespace Lumen

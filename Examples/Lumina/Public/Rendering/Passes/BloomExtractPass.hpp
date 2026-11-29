/**
 * @file BloomExtractPass.hpp
 * @brief Second Lumina pass: extraction of the bright bloom source.
 */

#pragma once

#include <Execution/RenderFrameBuilder.hpp>
#include <Rendering/CameraAccumulationState.hpp>

namespace Lumen
{

/**
 * @struct FBloomExtractPass
 * @brief Records the fullscreen bloom extraction draw into the first bloom target.
 */
struct FBloomExtractPass final
{
    [[nodiscard]] static FRenderExtensionExpected Record ( IRenderCompiledFrame &InFrame,
                                                           IRenderPassEncoder &InEncoder,
                                                           UInt32 InOrdinal,
                                                           const FRenderPipelineRef &InPipeline,
                                                           const FRenderBindingSetRef &InBindingSet,
                                                           const FRenderTextureViewRef &InTargetView,
                                                           const FRenderExtent3D &InExtent,
                                                           const FPostProcessConstants &InConstants ) noexcept;
};

} // namespace Lumen

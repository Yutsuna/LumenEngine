/**
 * @file BloomBlurPass.hpp
 * @brief Separable bloom blur pass used four times per Lumina frame.
 */

#pragma once

#include <Execution/RenderFrameBuilder.hpp>
#include <Rendering/CameraAccumulationState.hpp>

namespace Lumen
{

/**
 * @struct FBloomBlurPass
 * @brief Records one directional blur draw; the caller selects the axis with constants.
 */
struct FBloomBlurPass final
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

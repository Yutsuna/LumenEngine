/**
 * @file DisplayPass.hpp
 * @brief Final Lumina pass: tone mapping and presentation.
 */

#pragma once

#include <Execution/RenderFrameBuilder.hpp>
#include <Rendering/CameraAccumulationState.hpp>

namespace Lumen
{

/**
 * @struct FDisplayPass
 * @brief Records the fullscreen display draw into the presentable target.
 */
struct FDisplayPass final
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

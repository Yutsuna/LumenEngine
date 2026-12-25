/**
 * @file RenderSceneDepth.hpp
 * @brief The one depth convention of the renderer: reversed, 1 on the near plane and 0 on the far plane.
 * @details A floating point depth is precise near 0 and coarse near 1, and a perspective packs the distances near 1:
 *          reversing it spreads the precision evenly, so distant surfaces stay in order.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Matrix.hpp>
#include <Renderer/Execution/RenderPipelineState.hpp>
#include <RendererExport.hpp>

namespace Lumen
{

/** @brief Depth a target is cleared to before a scene is drawn: the far plane. */
inline constexpr Float32 SceneDepthClear = 0.0F;

/** @brief Keeps the nearest opaque surface, whatever the order of the draws. */
inline constexpr FRenderDepthState SceneDepthState{
    .Format  = ERenderFormat::D32Float,
    .bTest   = true,
    .bWrite  = true,
    .Compare = ERenderCompareFunction::GreaterEqual,
};

/** @brief Same test without a write: what is drawn with it is hidden by the scene and hides nothing drawn after it. */
inline constexpr FRenderDepthState SceneDepthTestState{
    .Format  = SceneDepthState.Format,
    .bTest   = true,
    .bWrite  = false,
    .Compare = SceneDepthState.Compare,
};

/**
 * @brief Converts the projection of a camera into the one a vertex shader must apply.
 * @details Cameras give a clip-space depth in [-w, w], nearest first. The device keeps [0, w], and the renderer reverses
 *          it: the z row becomes ( w row - z row ) / 2. The other rows do not change, so neither does the image.
 */
[[nodiscard]] RENDERER_EXPORT Maths::FMat4x4f ToDeviceProjection ( const Maths::FMat4x4f &InProjection ) noexcept;

} // namespace Lumen

/**
 * @file ShadowCascades.hpp
 * @brief Splits the view into the cascades of the sun shadow and places a shadow map over each.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Matrix.hpp>
#include <Maths/Vec.hpp>
#include <Renderer/Execution/RenderSettings.hpp>
#include <Renderer/Lighting/ShadingParams.hpp>
#include <Renderer/Raster/RasterFrameParams.hpp>
#include <Templates/Array.hpp>

namespace Lumen
{

namespace Raster
{

    /**
     * @struct FShadowCascades
     * @brief The shadow maps of one frame: what the surfaces read, and the matrix each map is drawn with.
     */
    struct FShadowCascades final
    {
        FShadowParams Params{};
        /** World to clip space of each map, with the depth of the device: nearer the sun is larger. */
        TArray<Maths::FMat4x4f, FShadowSettings::MaxCascades> ViewProjections{};
        UInt32 Count = 0U; /**< Maps to draw, zero when shadows are off. */
    };

    /**
     * @brief Places the cascades of a perspective view, up to InSettings.Distance.
     * @details The distance is split between a logarithmic and a uniform scheme. Each cascade covers the bounding sphere
     *          of its slice, so its size does not change when the camera turns, and moves by whole texels, so the edges of
     *          the shadows stay still when the camera does not move them.
     */
    [[nodiscard]] FShadowCascades BuildShadowCascades ( const Lighting::FCameraParams &InCamera,
                                                        Float32 InNearPlane,
                                                        const Maths::FVec3f &InSunDirection,
                                                        const FShadowSettings &InSettings ) noexcept;

} // namespace Raster

} // namespace Lumen

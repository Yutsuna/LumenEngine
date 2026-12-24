/**
 * @file SurfaceParams.hpp
 * @brief Packs an authored surface into the form the shaders read, the same for every rendering technique.
 */

#pragma once

#include <Renderer/Frame/RenderAssetTypes.hpp>
#include <Renderer/Lighting/ShadingParams.hpp>

namespace Lumen
{

namespace Lighting
{

    /** @brief Packs one surface; a metal transmits nothing, whatever its authored transmission. */
    [[nodiscard]] FPackedSurface PackSurface ( const FSurfaceDesc &InSurface ) noexcept;

} // namespace Lighting

} // namespace Lumen

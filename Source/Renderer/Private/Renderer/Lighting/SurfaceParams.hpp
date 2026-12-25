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

    /** @brief Radiance a surface emits, its strength applied. */
    [[nodiscard]] Maths::FVec3f ComputeEmittedRadiance ( const FPackedSurface &InSurface ) noexcept;

    /** @brief Luminance of a linear colour, with the weights the shaders rank emitted radiance with. */
    [[nodiscard]] Float32 ComputeLuminance ( const Maths::FVec3f &InColor ) noexcept;

} // namespace Lighting

} // namespace Lumen

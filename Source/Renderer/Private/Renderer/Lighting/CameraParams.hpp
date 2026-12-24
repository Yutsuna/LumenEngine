/**
 * @file CameraParams.hpp
 * @brief Camera basis extraction for primary ray generation.
 */

#pragma once

#include <Renderer/Lighting/ShadingParams.hpp>
#include <Rendering/RenderRecords.hpp>

namespace Lumen
{

namespace Lighting
{

    /** @brief Extracts camera basis and perspective parameters from the active camera record. */
    [[nodiscard]] FCameraParams ExtractCameraParams ( const FRenderCameraRecord *InCamera, Float32 InFallbackAspect ) noexcept;

} // namespace Lighting

} // namespace Lumen

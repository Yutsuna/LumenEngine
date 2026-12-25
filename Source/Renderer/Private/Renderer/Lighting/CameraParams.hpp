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

    /**
     * @brief Distance to the near plane of a perspective projection.
     * @return A small positive distance when the camera is missing or its projection is not a perspective.
     */
    [[nodiscard]] Float32 ExtractNearPlane ( const FRenderCameraRecord *InCamera ) noexcept;

} // namespace Lighting

} // namespace Lumen

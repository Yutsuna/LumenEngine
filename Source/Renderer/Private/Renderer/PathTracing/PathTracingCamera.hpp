/**
 * @file PathTracingCamera.hpp
 * @brief Camera basis extraction for primary ray generation.
 */

#pragma once

#include <Renderer/PathTracing/PathTracingConstants.hpp>
#include <Rendering/RenderRecords.hpp>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @brief Extracts camera basis and perspective parameters from the active camera record.
     * @param InCamera Active camera record, or null for the default identity camera.
     * @param InFallbackAspect Aspect ratio used if the projection matrix is degenerate.
     */
    [[nodiscard]] FPTCameraParams ExtractCameraParams ( const FRenderCameraRecord *InCamera, Float32 InFallbackAspect ) noexcept;

} // namespace PathTracing

} // namespace Lumen

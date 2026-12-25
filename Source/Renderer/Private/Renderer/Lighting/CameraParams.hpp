/**
 * @file CameraParams.hpp
 * @brief Camera basis extraction for primary ray generation.
 */

#pragma once

#include <RHI/Types/RHIExtent.hpp>
#include <Renderer/Lighting/ShadingParams.hpp>
#include <Rendering/RenderRecords.hpp>
#include <Rendering/RenderSnapshotView.hpp>

namespace Lumen
{

namespace Lighting
{

    /** @brief Camera a frame is drawn from: the active one, else one at the origin that looks down -Z. */
    [[nodiscard]] FRenderCameraRecord ResolveCamera ( const FRenderSnapshotView &InSnapshot ) noexcept;

    /**
     * @brief Extracts the basis and the perspective of a camera.
     * @param InOutputExtent Gives its aspect ratio to a camera whose projection is not a perspective.
     */
    [[nodiscard]] FCameraParams ExtractCameraParams ( const FRenderCameraRecord &InCamera,
                                                      const RHI::FRHIExtent3D &InOutputExtent ) noexcept;

    /**
     * @brief Distance to the near plane of a perspective projection.
     * @return A small positive distance when the projection of the camera is not a perspective.
     */
    [[nodiscard]] Float32 ExtractNearPlane ( const FRenderCameraRecord &InCamera ) noexcept;

} // namespace Lighting

} // namespace Lumen

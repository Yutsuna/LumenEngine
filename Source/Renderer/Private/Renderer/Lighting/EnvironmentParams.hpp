/**
 * @file EnvironmentParams.hpp
 * @brief Analytic sky, sun and cloud parameter packing from FRenderEnvironment.
 */

#pragma once

#include <Maths/Vec.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Execution/RenderSettings.hpp>
#include <Renderer/Lighting/ShadingParams.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace Lighting
{

    /**
     * Side in texels of the baked cloud noise: about 8 metres of the layer each. Reads are scattered, so what counts is
     * that the texture stays within the caches of the GPU.
     */
    inline constexpr UInt32 CloudNoiseSide = 512U;

    /**
     * @struct FEnvironmentParams
     * @brief Packed sun, sky and cloud parameters ready for the frame uniform block.
     */
    struct FEnvironmentParams final
    {
        FSunParams Sun;
        FSkyParams Sky;
        FCloudParams Clouds;
    };

    /** @brief Packs sun, analytic sky and cloud parameters from one frame environment. */
    [[nodiscard]] FEnvironmentParams
    BuildEnvironmentParams ( const FRenderEnvironment &InEnvironment,
                             const TOptional<Maths::FVec3f> &InUniformSkyOverride = {} ) noexcept;

    /**
     * @brief Exposure that maps the light level of the environment (sun on the ground plus sky) to the middle of
     *        the tone curve, bounded so that night stays darker than day.
     */
    [[nodiscard]] Float32 EstimateEnvironmentExposure ( const FEnvironmentParams &InEnvironment ) noexcept;

    /**
     * @brief How every technique presents an image shaded at InInternalExtent: its exposure is the authored one, times the
     *        automatic one when asked.
     */
    [[nodiscard]] FResolveParams BuildResolveParams ( const FImageSettings &InImage,
                                                      const FEnvironmentParams &InEnvironment,
                                                      const RHI::FRHIExtent3D &InInternalExtent,
                                                      const RHI::FRHIExtent3D &InOutputExtent ) noexcept;

} // namespace Lighting

} // namespace Lumen

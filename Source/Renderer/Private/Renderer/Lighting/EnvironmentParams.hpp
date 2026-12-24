/**
 * @file PathTracingSky.hpp
 * @brief Analytic sky, sun and cloud parameter packing from FRenderEnvironment.
 */

#pragma once

#include <Maths/Vec.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @struct FPTEnvironmentParams
     * @brief Packed sun, sky and cloud parameters ready for the frame uniform block.
     */
    struct FPTEnvironmentParams final
    {
        FPTSunParams Sun;
        FPTSkyParams Sky;
        FPTCloudParams Clouds;
    };

    /** @brief Packs sun, analytic sky and cloud parameters from one frame environment. */
    [[nodiscard]] FPTEnvironmentParams
    BuildEnvironmentParams ( const FRenderEnvironment &InEnvironment,
                             const TOptional<Maths::FVec3f> &InUniformSkyOverride = {} ) noexcept;

    /**
     * @brief Exposure that maps the light level of the environment (sun on the ground plus sky) to the middle of
     *        the tone curve, bounded so that night stays darker than day.
     */
    [[nodiscard]] Float32 EstimateEnvironmentExposure ( const FPTEnvironmentParams &InEnvironment ) noexcept;

} // namespace PathTracing

} // namespace Lumen

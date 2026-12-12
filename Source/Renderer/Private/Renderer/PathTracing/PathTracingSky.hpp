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

    /**
     * @brief Packs sun, analytic sky (interpolated by solar elevation) and cloud parameters.
     * @param InEnvironment Authored session environment.
     * @param InUniformSkyOverride Test-only uniform sky radiance; when engaged, both sky hemispheres
     *        receive this constant radiance and the cloud layer is suppressed.
     */
    [[nodiscard]] FPTEnvironmentParams
    BuildEnvironmentParams ( const FRenderEnvironment &InEnvironment,
                             const TOptional<Maths::FVec3f> &InUniformSkyOverride = {} ) noexcept;

} // namespace PathTracing

} // namespace Lumen

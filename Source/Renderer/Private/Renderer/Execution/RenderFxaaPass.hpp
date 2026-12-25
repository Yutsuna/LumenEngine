/**
 * @file RenderFxaaPass.hpp
 * @brief FXAA of the displayed image of either technique, before anything is drawn over it by a post feature.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Memory/SharedPtr.hpp>
#include <RHI/Bindings/IRHIBindingSet.hpp>
#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <RHI/Resources/IRHISampler.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <Renderer/Execution/RenderBarrierCache.hpp>
#include <Renderer/Execution/RenderFrameInput.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Execution/RenderPassTargets.hpp>
#include <Renderer/Execution/RenderSettings.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Renderer/Raster/RasterPipelines.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace RHI
{

    class IRHIDevice;
    class IRHICommandList;

} // namespace RHI

/**
 * @class FRenderFxaaPass
 * @brief Has the image drawn into a target of its own, then filters it into the frame target.
 * @details The technique records into the frame input Redirect returns; Record then writes the real target. The
 *          intermediate target is created on first use and released when the method changes.
 */
class FRenderFxaaPass final
{
public:

    /** @brief Creates the pipeline of the FXAA program of the set. */
    [[nodiscard]] static TExpected<FRenderFxaaPass, FRendererError> Create ( RHI::IRHIDevice &InDevice,
                                                                             const FRenderRasterShaderSet &InShaders ) noexcept;

public:

    /**
     * @brief InFrame with the intermediate target in place of the frame target, of the same extent. A new extent
     *        recreates it: no frame may still be using the previous one.
     */
    [[nodiscard]] TExpected<FRenderFrameInput, FRendererError> Redirect ( RHI::IRHIDevice &InDevice,
                                                                          const FRenderFrameInput &InFrame ) noexcept;

    /** @brief Filters the redirected image into the target of InFrame. */
    [[nodiscard]] TExpected<void, FRendererError>
    Record ( RHI::IRHICommandList &InCommandList, const FRenderFrameInput &InFrame, const FFxaaSettings &InSettings ) noexcept;

    /** @brief Releases the intermediate target; no frame may still be using it. */
    void Release () noexcept;

private:

    /**
     * @struct FTarget
     * @brief The intermediate image and the set it is read through.
     */
    struct FTarget final
    {
        FRenderPassTarget Image;
        TSharedRef<RHI::IRHIBindingSet> Set;
        RHI::FRHIExtent3D Extent{};
    };

    FRenderFxaaPass ( Raster::FFullscreenProgram InProgram, TSharedRef<RHI::IRHISampler> InSampler ) noexcept;

private:

    Raster::FFullscreenProgram Program;
    TSharedRef<RHI::IRHISampler> Sampler;
    TOptional<FTarget> Target;

    FRenderPassTransitions Transitions;
    FRenderBarrierCache BarrierCache;
    RHI::FRHIRenderingDesc RenderingDesc{};
};

} // namespace Lumen

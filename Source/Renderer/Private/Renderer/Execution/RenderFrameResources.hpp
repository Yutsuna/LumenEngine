/**
 * @file RenderFrameResources.hpp
 * @brief Move-only aggregate of the GPU objects one frame loop consumes.
 */

#pragma once

#include <Maths/Vec.hpp>
#include <RHI/Types/RHIExtent.hpp>

#include <Renderer/Execution/RenderForwardPass.hpp>
#include <Renderer/Execution/RenderFrameChannel.hpp>
#include <Renderer/Execution/RenderFxaaPass.hpp>
#include <Renderer/Execution/RenderGpuTimer.hpp>
#include <Renderer/Execution/RenderPresenter.hpp>
#include <Renderer/Execution/RenderReadback.hpp>
#include <Renderer/Execution/RenderTarget.hpp>
#include <Renderer/Execution/Renderer.hpp>
#include <Renderer/PathTracing/RenderPathTracingPass.hpp>
#include <Renderer/Raster/RenderRasterPass.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

/**
 * @struct FRenderFrameResources
 * @brief Pure data: each component owns its own creation and lifetime logic.
 */
struct FRenderFrameResources final
{
    FRenderFrameChannel Channel;
    FRenderGpuTimer GpuTimer;
    FRenderTarget Target;
    TOptional<FRenderPresenter> Presenter;
    TOptional<FRenderReadback> Readback;
    TOptional<FRenderForwardPass> ForwardPass;
    TOptional<FRenderRasterPass> RasterPass;
    TOptional<FRenderPathTracingPass> PathTracingPass;
    /** @brief Filters the image of either technique; present with the raster programs. */
    TOptional<FRenderFxaaPass> FxaaPass;
};

[[nodiscard]] TExpected<FRenderFrameResources, FRendererError>
CreateRenderFrameResources ( RHI::IRHIDevice &InDevice,
                             const FRendererDesc &InDesc,
                             const RHI::FRHIExtent3D &InExtent,
                             const TSharedPtr<RHI::IRHISwapchain> &InSwapchain,
                             const TOptional<Maths::FVec3f> &InInitialSkyOverride = {} ) noexcept;

} // namespace Lumen

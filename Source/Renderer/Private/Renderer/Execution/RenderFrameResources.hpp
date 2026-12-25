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
public:

    FRenderFrameChannel Channel;
    FRenderGpuTimer GpuTimer;
    FRenderTarget Target;
    TOptional<FRenderPresenter> Presenter;
    TOptional<FRenderReadback> Readback;
    TOptional<FRenderForwardPass> ForwardPass;
    TOptional<FRenderRasterPass> RasterPass;
    TOptional<FRenderPathTracingPass> PathTracingPass;
    /** Filters the image of either technique; present with the raster programs. */
    TOptional<FRenderFxaaPass> FxaaPass;

public:

    /**
     * @brief Creates the path tracing pass when bInPathTracing is set; shared by session creation and
     *        the live technique switch so both go through one construction path.
     */
    [[nodiscard]] static TExpected<void, FRendererError>
    CreatePathTracingPassIfNeeded ( TOptional<FRenderPathTracingPass> &OutPathTracingPass,
                                    RHI::IRHIDevice &InDevice,
                                    const FRenderSettings &InSettings,
                                    const FRenderPathTracingShaderSet &InShaders,
                                    const RHI::FRHIExtent3D &InExtent,
                                    const TOptional<Maths::FVec3f> &InInitialSkyOverride,
                                    Bool bInPathTracing ) noexcept;

private:

    friend TExpected<FRenderFrameResources, FRendererError>
    CreateRenderFrameResources ( RHI::IRHIDevice &InDevice,
                                 const FRendererDesc &InDesc,
                                 const RHI::FRHIExtent3D &InExtent,
                                 const TSharedPtr<RHI::IRHISwapchain> &InSwapchain,
                                 const TOptional<Maths::FVec3f> &InInitialSkyOverride ) noexcept;

    [[nodiscard]] static Bool IsPresentationEnabled ( const TSharedPtr<RHI::IRHISwapchain> &InSwapchain ) noexcept;
    [[nodiscard]] static Bool IsReadbackEnabled ( Bool bInPresentation,
                                                  const FRenderFrameReadbackDesc &InReadbackDesc,
                                                  const RHI::FRHIExtent3D &InExtent ) noexcept;
    [[nodiscard]] static Bool IsForwardPassEnabled ( const FRenderShaderSet &InShaders ) noexcept;

    [[nodiscard]] static TExpected<void, FRendererError>
    CreatePresenterIfNeeded ( TOptional<FRenderPresenter> &OutPresenter,
                              RHI::IRHIDevice &InDevice,
                              const TSharedPtr<RHI::IRHISwapchain> &InSwapchain,
                              const RHI::FRHIExtent3D &InExtent,
                              Bool bInPresentation ) noexcept;

    [[nodiscard]] static TExpected<void, FRendererError>
    CreateForwardPassIfNeeded ( TOptional<FRenderForwardPass> &OutForwardPass,
                                RHI::IRHIDevice &InDevice,
                                const FRenderShaderSet &InShaders,
                                Bool bInForwardPass ) noexcept;

    [[nodiscard]] static TExpected<void, FRendererError> CreateReadbackIfNeeded ( TOptional<FRenderReadback> &OutReadback,
                                                                                  RHI::IRHIDevice &InDevice,
                                                                                  UInt64 InCapacity,
                                                                                  Bool bInReadback ) noexcept;
};

[[nodiscard]] TExpected<FRenderFrameResources, FRendererError>
CreateRenderFrameResources ( RHI::IRHIDevice &InDevice,
                             const FRendererDesc &InDesc,
                             const RHI::FRHIExtent3D &InExtent,
                             const TSharedPtr<RHI::IRHISwapchain> &InSwapchain,
                             const TOptional<Maths::FVec3f> &InInitialSkyOverride = {} ) noexcept;

} // namespace Lumen

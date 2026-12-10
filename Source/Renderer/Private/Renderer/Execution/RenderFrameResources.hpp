/**
 * @file RenderFrameResources.hpp
 * @brief Move-only aggregate of the GPU objects one frame loop consumes.
 */

#pragma once

#include <RHI/Types/RHIExtent.hpp>

#include <Renderer/Execution/RenderForwardPass.hpp>
#include <Renderer/Execution/RenderFrameChannel.hpp>
#include <Renderer/Execution/RenderPresenter.hpp>
#include <Renderer/Execution/RenderReadback.hpp>
#include <Renderer/Execution/RenderTarget.hpp>
#include <Renderer/Execution/Renderer.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

/**
 * @struct FRenderFrameResources
 * @brief Pure data: each component owns its own creation and lifetime logic.
 * @details The enabling predicates and guarded creations are private statics used only by the factory below.
 */
struct FRenderFrameResources final
{
public:

    FRenderFrameChannel Channel;
    FRenderTarget Target;
    TOptional<FRenderPresenter> Presenter;
    TOptional<FRenderReadback> Readback;
    TOptional<FRenderForwardPass> ForwardPass;

private:

    friend TExpected<FRenderFrameResources, FRendererError>
    CreateRenderFrameResources ( RHI::IRHIDevice &InDevice,
                                 const FRendererDesc &InDesc,
                                 const RHI::FRHIExtent3D &InExtent,
                                 const TSharedPtr<RHI::IRHISwapchain> &InSwapchain ) noexcept;

    /** @brief Returns whether a valid swapchain enables presentation. */
    [[nodiscard]] static Bool IsPresentationEnabled ( const TSharedPtr<RHI::IRHISwapchain> &InSwapchain ) noexcept;

    /** @brief Returns whether readback is enabled: no presentation and capacity covers the whole RGBA8 frame. */
    [[nodiscard]] static Bool IsReadbackEnabled ( Bool bInPresentation,
                                                  const FRenderFrameReadbackDesc &InReadbackDesc,
                                                  const RHI::FRHIExtent3D &InExtent ) noexcept;

    /** @brief Returns whether both shader stages carry bytecode for the forward pass. */
    [[nodiscard]] static Bool IsForwardPassEnabled ( const FRenderShaderSet &InShaders ) noexcept;

    /** @brief Creates the presenter into OutPresenter when enabled; leaves it empty otherwise. */
    [[nodiscard]] static TExpected<void, FRendererError>
    CreatePresenterIfNeeded ( TOptional<FRenderPresenter> &OutPresenter,
                              RHI::IRHIDevice &InDevice,
                              const TSharedPtr<RHI::IRHISwapchain> &InSwapchain,
                              const RHI::FRHIExtent3D &InExtent,
                              Bool bInPresentation ) noexcept;

    /** @brief Creates the forward pass into OutForwardPass when enabled; leaves it empty otherwise. */
    [[nodiscard]] static TExpected<void, FRendererError>
    CreateForwardPassIfNeeded ( TOptional<FRenderForwardPass> &OutForwardPass,
                                RHI::IRHIDevice &InDevice,
                                const FRenderShaderSet &InShaders,
                                Bool bInForwardPass ) noexcept;

    /** @brief Creates the readback copy into OutReadback when enabled; leaves it empty otherwise. */
    [[nodiscard]] static TExpected<void, FRendererError> CreateReadbackIfNeeded ( TOptional<FRenderReadback> &OutReadback,
                                                                                  RHI::IRHIDevice &InDevice,
                                                                                  UInt64 InCapacity,
                                                                                  Bool bInReadback ) noexcept;
};

/**
 * @brief Creates the channel, the target and the optional presentation/forward/readback components.
 * @param InSwapchain Valid swapchain enables presentation and disables readback.
 */
[[nodiscard]] TExpected<FRenderFrameResources, FRendererError>
CreateRenderFrameResources ( RHI::IRHIDevice &InDevice,
                             const FRendererDesc &InDesc,
                             const RHI::FRHIExtent3D &InExtent,
                             const TSharedPtr<RHI::IRHISwapchain> &InSwapchain ) noexcept;

} // namespace Lumen

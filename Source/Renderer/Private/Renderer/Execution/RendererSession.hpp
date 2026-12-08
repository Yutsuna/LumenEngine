/**
 * @file RendererSession.hpp
 * @brief Composition root of one Start..Stop renderer lifetime.
 */

#pragma once

#include <HAL/PlatformMutex.hpp>
#include <Memory/SharedPtr.hpp>

#include <Renderer/Backend/RenderBackendSelection.hpp>
#include <Renderer/Backend/RenderFeatureHost.hpp>
#include <Renderer/Execution/RenderExecutor.hpp>
#include <Renderer/Execution/RenderFrameLoop.hpp>
#include <Renderer/Execution/RenderFrameResources.hpp>
#include <Renderer/Execution/Renderer.hpp>
#include <Renderer/Execution/RendererAssets.hpp>

#include <Templates/Optional.hpp>

namespace Lumen
{

/**
 * @struct FRendererSession
 * @brief Owns the executor, the selected backend and the frame resources; contains no frame logic.
 * @details Render-thread commands are dispatched to FRenderFrameLoop; every other method is a
 *          one-line control-plane delegation.
 */
struct FRendererSession final : IRenderCommandHandler
{
    FRendererSession () noexcept = default;

public:

    [[nodiscard]] TExpected<void, FRendererError> Start ( const FRendererDesc &InDesc ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RequestRender ( UInt64 InFrameIndex ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RequestResize ( const FRenderExtent3D &InExtent ) noexcept;

public:

    void RequestStop () noexcept;
    void Join () noexcept;
    void SwapStatusBuffers () noexcept;
    void HandleRenderCommand ( const FRenderCommand &InCommand, FRenderFrameStatus &InOutStatus ) noexcept override;

public:

    [[nodiscard]] Bool IsRunning () const noexcept;
    [[nodiscard]] const FString &GetDeviceName () const noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RegisterGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept;
    [[nodiscard]] TOptional<TSpan<const Byte>> GetReadbackData () const noexcept;
    [[nodiscard]] const FRenderFrameStatus &GetStatus () const noexcept;
    [[nodiscard]] const TOptional<FRendererError> &GetLastError () const noexcept;

private:

    friend struct FRendererInternalAccess;

    FRenderExecutor Executor;
    FSelectedRenderBackend Backend;
    TSharedPtr<FRenderFeatureHost> FeatureHost;
    FRenderSnapshotStream *SnapshotStream = nullptr;
    TOptional<FRenderFrameResources> Resources;
    FRendererAssets Assets;
    TOptional<FRenderFrameLoop> Loop;
    TOptional<TSharedRef<RHI::IRHIDevice>> InjectedDevice;
    TSharedPtr<RHI::IRHISwapchain> InjectedSwapchain;

    /**
     * @brief Coalescing state for resize requests: only the latest extent is ever applied.
     * @details RequestResize overwrites PendingResizeExtent on every call; the render thread drains it
     *          (falling back to LastResizeExtent for superseded commands queued behind it) so a burst of
     *          intermediate extents costs one rebuild instead of one per queued command.
     */
    HAL::FPlatformMutex ResizeMutex;
    TOptional<FRenderExtent3D> PendingResizeExtent;
    TOptional<FRenderExtent3D> LastResizeExtent;
};

/**
 * @struct FRendererInternalAccess
 * @brief Private test seam over the facade's session.
 */
struct FRendererInternalAccess final
{
    [[nodiscard]] static FRendererSession &Get ( FRenderer &InRenderer ) noexcept;
    static void SetInjectedDevice ( FRenderer &InRenderer,
                                    TSharedRef<RHI::IRHIDevice> InDevice,
                                    TSharedPtr<RHI::IRHISwapchain> InSwapchain ) noexcept;
};

} // namespace Lumen

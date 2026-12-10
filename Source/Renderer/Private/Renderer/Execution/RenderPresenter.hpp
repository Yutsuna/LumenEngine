/**
 * @file RenderPresenter.hpp
 * @brief Swapchain presentation: image acquisition, views and present synchronization.
 */

#pragma once

#include <Memory/SharedPtr.hpp>
#include <RHI/Presentation/IRHISwapchain.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <RHI/Synchronization/IRHISemaphore.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace RHI
{

    class IRHIDevice;
    class IRHIQueue;

} // namespace RHI

/**
 * @class FRenderPresenter
 * @brief Owns the swapchain views, the present semaphore and the currently acquired image.
 */
class FRenderPresenter final
{
public:

    /** @brief Creates the per-image views and the binary present semaphore. */
    [[nodiscard]] static TExpected<FRenderPresenter, FRendererError>
    Create ( RHI::IRHIDevice &InDevice, TSharedPtr<RHI::IRHISwapchain> InSwapchain, const RHI::FRHIExtent3D &InExtent ) noexcept;

public:

    FRenderPresenter ( const FRenderPresenter & )           = delete;
    FRenderPresenter &operator=( const FRenderPresenter & ) = delete;
    FRenderPresenter ( FRenderPresenter && )                = default;
    FRenderPresenter &operator=( FRenderPresenter && )      = delete;
    ~FRenderPresenter ()                                    = default;

public:

    /** @brief Acquires the next image; recreates the swapchain once on OutOfDate. */
    [[nodiscard]] TExpected<void, FRendererError> Acquire () noexcept;

    /** @brief Presents the acquired image and releases it; no-op without an acquired image. */
    [[nodiscard]] TExpected<void, FRendererError> Present ( RHI::IRHIQueue &InQueue ) noexcept;

    /** @brief Resizes the swapchain and recreates its views; the caller must have drained the GPU. */
    [[nodiscard]] TExpected<void, FRendererError> Resize ( const RHI::FRHIExtent3D &InExtent ) noexcept;

    /** @brief Returns whether the presenter has acquired an image. */
    [[nodiscard]] Bool HasAcquired () const noexcept;

    /** @brief Returns whether the swapchain is suboptimal. */
    [[nodiscard]] Bool IsSuboptimal () const noexcept;

    /** @brief Acquired image texture; valid only while HasAcquired. */
    [[nodiscard]] const TSharedRef<RHI::IRHITexture> &GetAcquiredTexture () const noexcept;

    /** @brief Acquired image view; valid only while HasAcquired. */
    [[nodiscard]] const TSharedRef<RHI::IRHITextureView> &GetAcquiredView () const noexcept;

    /** @brief Returns the acquire semaphore; valid only while HasAcquired. */
    [[nodiscard]] const TSharedPtr<RHI::IRHISemaphore> &GetAcquireSemaphore () const noexcept;

    /** @brief Returns the render complete semaphore; valid only while HasAcquired. */
    [[nodiscard]] TSharedPtr<RHI::IRHISemaphore> GetRenderComplete () const noexcept;

private:

    FRenderPresenter ( RHI::IRHIDevice &InDevice,
                       TSharedPtr<RHI::IRHISwapchain> InSwapchain,
                       TSharedRef<RHI::IRHISemaphore> InRenderComplete,
                       TVector<TSharedRef<RHI::IRHITextureView>> InViews,
                       const RHI::FRHIExtent3D &InExtent ) noexcept;

    [[nodiscard]] static TExpected<TVector<TSharedRef<RHI::IRHITextureView>>, FRendererError>
    CreateViews ( RHI::IRHIDevice &InDevice, const TSharedPtr<RHI::IRHISwapchain> &InSwapchain ) noexcept;

private:

    RHI::IRHIDevice &Device; /**< Borrowed, out-live the presenter */
    TSharedPtr<RHI::IRHISwapchain> Swapchain;
    TSharedRef<RHI::IRHISemaphore> RenderComplete;
    TVector<TSharedRef<RHI::IRHITextureView>> Views;
    RHI::FRHIAcquiredImage Acquired;
    TOptional<TSharedRef<RHI::IRHITexture>> AcquiredTexture;
    RHI::FRHIExtent3D Extent;
    Bool bHasAcquired = false;
    Bool bSuboptimal  = false;
};

} // namespace Lumen

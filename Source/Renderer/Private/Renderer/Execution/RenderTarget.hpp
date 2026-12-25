/**
 * @file RenderTarget.hpp
 * @brief Offscreen color target owned by the renderer.
 */

#pragma once

#include <Memory/SharedPtr.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Templates/Expected.hpp>

namespace Lumen
{

namespace RHI
{
    class IRHIDevice;
}

/**
 * @class FRenderTarget
 * @brief One RGBA8 offscreen texture and its view, recreated on resize.
 */
class FRenderTarget final
{
public:

    /** @brief Creates the target texture and view; bInCopySource adds the readback copy usage. */
    [[nodiscard]] static TExpected<FRenderTarget, FRendererError>
    Create ( RHI::IRHIDevice &InDevice, const RHI::FRHIExtent3D &InExtent, Bool bInCopySource ) noexcept;

    FRenderTarget ( const FRenderTarget & )           = delete;
    FRenderTarget &operator=( const FRenderTarget & ) = delete;
    FRenderTarget ( FRenderTarget && )                = default;
    FRenderTarget &operator=( FRenderTarget && )      = default;
    ~FRenderTarget ()                                 = default;

public:

    [[nodiscard]] const TSharedRef<RHI::IRHITexture> &GetTexture () const noexcept;
    [[nodiscard]] const TSharedRef<RHI::IRHITextureView> &GetView () const noexcept;
    [[nodiscard]] const RHI::FRHIExtent3D &GetExtent () const noexcept;

    /** @brief Recreates the texture and view at the new extent through the creation path. */
    [[nodiscard]] TExpected<void, FRendererError> Resize ( RHI::IRHIDevice &InDevice,
                                                           const RHI::FRHIExtent3D &InExtent ) noexcept;

private:

    FRenderTarget ( TSharedRef<RHI::IRHITexture> InTexture,
                    TSharedRef<RHI::IRHITextureView> InView,
                    const RHI::FRHIExtent3D &InExtent,
                    Bool bInCopySource ) noexcept;

private:

    TSharedRef<RHI::IRHITexture> Texture;
    TSharedRef<RHI::IRHITextureView> View;
    RHI::FRHIExtent3D Extent;
    Bool bCopySource = false;
};

} // namespace Lumen

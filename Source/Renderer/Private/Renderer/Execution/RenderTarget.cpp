/**
 * @file RenderTarget.cpp
 * @brief Implements the offscreen color target.
 */

#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Resources/RHITextureDesc.hpp>
#include <RHI/Resources/RHITextureViewDesc.hpp>
#include <Renderer/Execution/RenderExecutionError.hpp>
#include <Renderer/Execution/RenderTarget.hpp>
#include <utility>

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderTarget, Lumen::ERendererError>
Lumen::FRenderTarget::Create ( RHI::IRHIDevice &InDevice, const RHI::FRHIExtent3D &InExtent, const Bool bInCopySource ) noexcept
{
    /**
     * INFO: Assemble texture and view through their creation steps so Resize shares both.
     */

    LUMEN_EXPECT( CreatedTexture, CreateTexture( InDevice, InExtent, bInCopySource ) );
    LUMEN_EXPECT( CreatedView, CreateView( InDevice, CreatedTexture ) );
    return FRenderTarget( CreatedTexture, CreatedView, InExtent, bInCopySource );
}

/* */

const Lumen::TSharedRef<Lumen::RHI::IRHITexture> &Lumen::FRenderTarget::GetTexture () const noexcept
{
    return Texture;
}

/* */

const Lumen::TSharedRef<Lumen::RHI::IRHITextureView> &Lumen::FRenderTarget::GetView () const noexcept
{
    return View;
}

/* */

const Lumen::RHI::FRHIExtent3D &Lumen::FRenderTarget::GetExtent () const noexcept
{
    return Extent;
}

/* */

Lumen::TExpected<void, Lumen::ERendererError> Lumen::FRenderTarget::Resize ( RHI::IRHIDevice &InDevice,
                                                                             const RHI::FRHIExtent3D &InExtent ) noexcept
{
    LUMEN_EXPECT( Replacement, Create( InDevice, InExtent, bCopySource ) );
    *this = std::move( Replacement );
    return {};
}

/**
 * Private
 */

Lumen::FRenderTarget::FRenderTarget ( TSharedRef<RHI::IRHITexture> InTexture,
                                      TSharedRef<RHI::IRHITextureView> InView,
                                      const RHI::FRHIExtent3D &InExtent,
                                      const Bool bInCopySource ) noexcept
    : Texture( std::move( InTexture ) ), View( std::move( InView ) ), Extent( InExtent ), bCopySource( bInCopySource )
{
    /* */
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHITexture>, Lumen::ERendererError> Lumen::FRenderTarget::CreateTexture (
    RHI::IRHIDevice &InDevice, const RHI::FRHIExtent3D &InExtent, const Bool bInCopySource ) noexcept
{
    /**
     * INFO: Always a render target; add copy-source only when readback support is requested.
     */

    RHI::ERHIResourceUsage Usage = RHI::ERHIResourceUsage::RenderTarget;
    if ( bInCopySource )
    {
        Usage |= RHI::ERHIResourceUsage::CopySource;
    }

    /**
     * INFO: Create the RGBA8 texture at the requested extent.
     */

    const TExpected<TSharedRef<RHI::IRHITexture>, RHI::FRHIError> TextureResult = InDevice.CreateTexture( {
        .Extent         = InExtent,
        .Format         = RHI::ERHIFormat::RGBA8Unorm,
        .Usage          = Usage,
        .OptimizedClear = RHI::FRHIColorClearValue{},
    } );

    if ( not TextureResult ) [[unlikely]]
    {
        return RenderCreationFailed();
    }
    return *TextureResult;
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHITextureView>, Lumen::ERendererError>
Lumen::FRenderTarget::CreateView ( RHI::IRHIDevice &InDevice, const TSharedRef<RHI::IRHITexture> &InTexture ) noexcept
{
    /**
     * INFO: Create the single default view over the just-created texture.
     */

    RHI::FRHITextureViewDesc ViewDesc;
    ViewDesc.Texture                                                             = InTexture;
    const TExpected<TSharedRef<RHI::IRHITextureView>, RHI::FRHIError> ViewResult = InDevice.CreateTextureView( ViewDesc );
    if ( not ViewResult ) [[unlikely]]
    {
        return RenderCreationFailed();
    }
    return *ViewResult;
}

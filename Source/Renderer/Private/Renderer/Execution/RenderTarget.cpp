/**
 * @file RenderTarget.cpp
 * @brief Implements the offscreen color target.
 */

#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Resources/RHITextureDesc.hpp>
#include <RHI/Resources/RHITextureViewDesc.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RenderTarget.hpp>
#include <utility>

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderTarget, Lumen::FRendererError>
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

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderTarget::Resize ( RHI::IRHIDevice &InDevice,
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

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHITexture>, Lumen::FRendererError> Lumen::FRenderTarget::CreateTexture (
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

    LUMEN_EXPECT( Texture, InDevice.CreateTexture( {
                               .Extent         = InExtent,
                               .Format         = RHI::ERHIFormat::RGBA8Unorm,
                               .Usage          = Usage,
                               .OptimizedClear = RHI::FRHIColorClearValue{},
                           } ) );
    return Texture;
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHITextureView>, Lumen::FRendererError>
Lumen::FRenderTarget::CreateView ( RHI::IRHIDevice &InDevice, const TSharedRef<RHI::IRHITexture> &InTexture ) noexcept
{
    /**
     * INFO: Create the single default view over the just-created texture.
     */

    RHI::FRHITextureViewDesc ViewDesc;
    ViewDesc.Texture = InTexture;
    LUMEN_EXPECT( View, InDevice.CreateTextureView( ViewDesc ) );
    return View;
}

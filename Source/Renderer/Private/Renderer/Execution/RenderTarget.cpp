/**
 * @file RenderTarget.cpp
 * @brief Implements the offscreen color target.
 */

#include <Renderer/Execution/RenderTarget.hpp>

#include <RHI/Resources/RHITextureDesc.hpp>
#include <Renderer/Execution/RenderPassTargets.hpp>

#include <utility>

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderTarget, Lumen::FRendererError>
Lumen::FRenderTarget::Create ( RHI::IRHIDevice &InDevice, const RHI::FRHIExtent3D &InExtent, const Bool bInCopySource ) noexcept
{
    /**
     * INFO: Always a render target; add copy-source only when readback support is requested.
     */

    RHI::ERHIResourceUsage Usage = RHI::ERHIResourceUsage::RenderTarget;
    if ( bInCopySource )
    {
        Usage |= RHI::ERHIResourceUsage::CopySource;
    }

    LUMEN_EXPECT( Created, FRenderPassTarget::Create( InDevice, {
                                                                    .Extent         = InExtent,
                                                                    .Format         = RHI::ERHIFormat::RGBA8Unorm,
                                                                    .Usage          = Usage,
                                                                    .OptimizedClear = RHI::FRHIColorClearValue{},
                                                                } ) );
    return FRenderTarget( *Created.Texture, *Created.View, InExtent, bInCopySource );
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

/**
 * @file RenderPresenter.cpp
 * @brief Implements swapchain presentation.
 */

#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Resources/RHITextureViewDesc.hpp>
#include <RHI/Synchronization/RHISemaphoreDesc.hpp>
#include <Renderer/Execution/RenderExecutionError.hpp>
#include <Renderer/Execution/RenderPresenter.hpp>
#include <utility>

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderPresenter, Lumen::ERendererError> Lumen::FRenderPresenter::Create (
    RHI::IRHIDevice &InDevice, TSharedPtr<RHI::IRHISwapchain> InSwapchain, const RHI::FRHIExtent3D &InExtent ) noexcept
{

    /**
     * INFO:
     */

    const RHI::FRHISemaphoreDesc SemaphoreDesc = { .Type = RHI::ERHISemaphoreType::Binary, .DebugName = {} };
    const TExpected SemaphoreResult            = InDevice.CreateSemaphore( SemaphoreDesc );

    if ( not SemaphoreResult ) [[unlikely]]
    {
        return RenderCreationFailed();
    }

    LUMEN_EXPECT( Views, CreateViews( InDevice, InSwapchain ) );
    return FRenderPresenter( InDevice, std::move( InSwapchain ), *SemaphoreResult, std::move( Views ), InExtent );
}

/* */

Lumen::TExpected<void, Lumen::ERendererError> Lumen::FRenderPresenter::Acquire () noexcept
{
    TExpected Result = Swapchain->AcquireNextImage();
    if ( not Result and Result.Error().Code == RHI::ERHIErrorCode::OutOfDate )
    {
        /**
         * INFO: One recreation attempt; a second OutOfDate is reported to the caller.
         */

        if ( not Resize( Extent ).HasValue() ) [[unlikely]]
        {
            return RenderRHIError();
        }
        Result = Swapchain->AcquireNextImage();
    }

    if ( not Result ) [[unlikely]]
    {
        return MakeUnexpected( Result.Error().Code == RHI::ERHIErrorCode::OutOfDate ? ERendererError::SwapchainOutOfDate
                                                                                    : ERendererError::RHIError );
    }

    /**
     * INFO: Ensure the acquired image index is valid and get the image.
     */

    Acquired = *Result;
    if ( Acquired.ImageIndex >= Views.size() ) [[unlikely]]
    {
        return RenderRHIError();
    }

    /**
     * INFO: Acquire the image from the swapchain and update state.
     */

    const TExpected ImageResult = Swapchain->GetImage( Acquired.ImageIndex );
    if ( not ImageResult ) [[unlikely]]
    {
        return RenderRHIError();
    }

    /**
     * INFO: Emplace the acquired image into the texture and update state.
     */

    AcquiredTexture.Emplace( *ImageResult );
    bHasAcquired = true;
    bSuboptimal  = Acquired.bSuboptimal;
    return {};
}

/* */

Lumen::TExpected<void, Lumen::ERendererError> Lumen::FRenderPresenter::Present ( RHI::IRHIQueue &InQueue ) noexcept
{
    if ( not bHasAcquired )
    {
        return {};
    }

    /**
     * INFO: Present the acquired image to the swapchain and update state.
     */

    const RHI::FRHIExpected Presented = Swapchain->Present( InQueue, Acquired, RenderComplete.Get() );
    bHasAcquired                      = false;
    AcquiredTexture.Reset();

    if ( not Presented ) [[unlikely]]
    {
        return MakeUnexpected( Presented.Error().Code == RHI::ERHIErrorCode::OutOfDate ? ERendererError::SwapchainOutOfDate
                                                                                       : ERendererError::RHIError );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::ERendererError> Lumen::FRenderPresenter::Resize ( const RHI::FRHIExtent3D &InExtent ) noexcept
{
    if ( not Swapchain->Resize( InExtent ).HasValue() ) [[unlikely]]
    {
        return RenderRHIError();
    }

    /**
     * INFO: Resize the swapchain and update state.
     */

    LUMEN_EXPECT( Replacement, CreateViews( Device, Swapchain ) );
    Views  = std::move( Replacement );
    Extent = InExtent;
    return {};
}

/* */

Lumen::Bool Lumen::FRenderPresenter::HasAcquired () const noexcept
{
    return bHasAcquired;
}

/* */

Lumen::Bool Lumen::FRenderPresenter::IsSuboptimal () const noexcept
{
    return bSuboptimal;
}

/* */

const Lumen::TSharedRef<Lumen::RHI::IRHITexture> &Lumen::FRenderPresenter::GetAcquiredTexture () const noexcept
{
    return *AcquiredTexture;
}

/* */

const Lumen::TSharedRef<Lumen::RHI::IRHITextureView> &Lumen::FRenderPresenter::GetAcquiredView () const noexcept
{
    return Views.at( Acquired.ImageIndex );
}

/* */

const Lumen::TSharedPtr<Lumen::RHI::IRHISemaphore> &Lumen::FRenderPresenter::GetAcquireSemaphore () const noexcept
{
    return Acquired.AcquireSemaphore;
}

/* */

Lumen::TSharedPtr<Lumen::RHI::IRHISemaphore> Lumen::FRenderPresenter::GetRenderComplete () const noexcept
{
    return { RenderComplete };
}

/**
 * Private
 */

Lumen::FRenderPresenter::FRenderPresenter ( RHI::IRHIDevice &InDevice,
                                            TSharedPtr<RHI::IRHISwapchain> InSwapchain,
                                            TSharedRef<RHI::IRHISemaphore> InRenderComplete,
                                            TVector<TSharedRef<RHI::IRHITextureView>> InViews,
                                            const RHI::FRHIExtent3D &InExtent ) noexcept
    : Device( InDevice ), Swapchain( std::move( InSwapchain ) ), RenderComplete( std::move( InRenderComplete ) ),
      Views( std::move( InViews ) ), Extent( InExtent )
{
    /* */
}

/* */

Lumen::TExpected<Lumen::TVector<Lumen::TSharedRef<Lumen::RHI::IRHITextureView>>, Lumen::ERendererError>
Lumen::FRenderPresenter::CreateViews ( RHI::IRHIDevice &InDevice, const TSharedPtr<RHI::IRHISwapchain> &InSwapchain ) noexcept
{

    /**
     * INFO: Pre-allocate memory for the views.
     */
    TVector<TSharedRef<RHI::IRHITextureView>> Views;
    Views.reserve( InSwapchain->GetImageCount() );

    /**
     * INFO: For each image
     */

    for ( UInt32 ImageIndex = 0U; ImageIndex < InSwapchain->GetImageCount(); ++ImageIndex )
    {
        /**
         * INFO: Get valid image
         */
        const TExpected ImageResult = InSwapchain->GetImage( ImageIndex );
        if ( not ImageResult ) [[unlikely]]
        {
            return RenderCreationFailed();
        }

        /**
         * INFO: Create texture view for the image.
         */

        RHI::FRHITextureViewDesc ViewDesc;
        ViewDesc.Texture           = *ImageResult;
        const TExpected ViewResult = InDevice.CreateTextureView( ViewDesc );

        if ( not ViewResult ) [[unlikely]]
        {
            return RenderCreationFailed();
        }

        /**
         * INFO: Add the view to the list.
         */

        Views.push_back( *ViewResult );
    }

    return Views;
}

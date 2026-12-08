/**
 * @file RHIValidationSwapchain.cpp
 * @brief Implements validated swapchain image acquisition and presentation.
 */

#include "RHIValidationSwapchain.hpp"
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Synchronization/IRHISemaphore.hpp>
#include <RHI/Validation/RHIValidation.hpp>

/**
 * Public
 */

Lumen::RHI::FRHIValidationSwapchain::FRHIValidationSwapchain ( TSharedRef<IRHISwapchain> InUnderlying,
                                                               TSharedPtr<FRHIValidationState> InState ) noexcept
    : Underlying( std::move( InUnderlying ) ), State( std::move( InState ) )
{
    State->Track( *Underlying, ERHIValidationObjectKind::Swapchain );
    RebuildImages();
}

Lumen::RHI::FRHIValidationSwapchain::~FRHIValidationSwapchain () noexcept
{
    Images.clear();
    State->Untrack( *Underlying );
}

LUMEN_RHI_VALIDATION_OBJECT_FORWARDERS( FRHIValidationSwapchain )

const Lumen::RHI::FRHISwapchainDesc &Lumen::RHI::FRHIValidationSwapchain::GetDesc () const noexcept
{
    return Underlying->GetDesc();
}

const Lumen::RHI::FRHISwapchainCapabilities &Lumen::RHI::FRHIValidationSwapchain::GetCapabilities () const noexcept
{
    return Underlying->GetCapabilities();
}

Lumen::UInt32 Lumen::RHI::FRHIValidationSwapchain::GetImageCount () const noexcept
{
    return static_cast<UInt32>( Images.size() );
}

void Lumen::RHI::FRHIValidationSwapchain::RebuildImages () noexcept
{
    TVector<TSharedRef<IRHITexture>> NewImages;
    const UInt32 Count = Underlying->GetImageCount();
    NewImages.reserve( Count );
    for ( UInt32 Index = 0U; Index < Count; ++Index )
    {
        Underlying->GetImage( Index ).Inspect( [this, &NewImages] ( const TSharedRef<IRHITexture> &InImage ) noexcept
        {
            NewImages.emplace_back( MakeShared<FRHIValidationTexture>( InImage, State ) );
        } );
    }
    Images = std::move( NewImages );
    Acquired.assign( Images.size(), false );
}

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHITexture>, Lumen::RHI::FRHIError>
Lumen::RHI::FRHIValidationSwapchain::GetImage ( const UInt32 InIndex ) const noexcept
{
    if ( InIndex >= Images.size() )
    {
        if ( State->GetReporter()->GetDesc().IsEnabled( ERHIValidationFlags::Presentation ) )
        {
            return MakeUnexpected<FRHIError>( State->GetReporter()
                                                  ->Reject( ERHIValidationMessageCode::InvalidPresentation,
                                                            ERHIErrorCondition::Presentation,
                                                            "Swapchain image index is out of range", this )
                                                  .Error() );
        }
        return MakeUnexpected<FRHIError>( MakeRHIInvalidPresentation( "Swapchain image index is out of range" ) );
    }
    return Images[InIndex];
}

Lumen::TExpected<Lumen::RHI::FRHIAcquiredImage, Lumen::RHI::FRHIError>
Lumen::RHI::FRHIValidationSwapchain::AcquireNextImage () noexcept
{
    const Bool bValidate = State->GetReporter()->GetDesc().IsEnabled( ERHIValidationFlags::Presentation );
    Bool bAllAcquired    = not Acquired.empty();
    for ( const Bool bAcquired : Acquired )
    {
        bAllAcquired = bAllAcquired and bAcquired;
    }
    if ( bValidate and bAllAcquired )
    {
        return MakeUnexpected<FRHIError>( State->GetReporter()
                                              ->Reject( ERHIValidationMessageCode::InvalidPresentation,
                                                        ERHIErrorCondition::Presentation, "Every swapchain image is acquired",
                                                        this )
                                              .Error() );
    }
    return Underlying->AcquireNextImage().AndThen(
        [this, bValidate] ( FRHIAcquiredImage InImage ) noexcept -> TExpected<FRHIAcquiredImage, FRHIError>
    {
        if ( InImage.ImageIndex >= Images.size() )
        {
            if ( bValidate )
            {
                return MakeUnexpected<FRHIError>( State->GetReporter()
                                                      ->Reject( ERHIValidationMessageCode::InvalidPresentation,
                                                                ERHIErrorCondition::Presentation,
                                                                "Backend returned an invalid image index", this )
                                                      .Error() );
            }
            return MakeUnexpected<FRHIError>( MakeRHIInvalidPresentation( "Backend returned an invalid image index" ) );
        }
        Acquired[InImage.ImageIndex] = true;
        InImage.Image                = Images[InImage.ImageIndex];
        return InImage;
    } );
}

Lumen::RHI::FRHIExpected Lumen::RHI::FRHIValidationSwapchain::Present ( IRHIQueue &InQueue,
                                                                        const FRHIAcquiredImage &InImage,
                                                                        IRHISemaphore *InRenderComplete ) noexcept
{
    const Bool bValidate = State->GetReporter()->GetDesc().IsEnabled( ERHIValidationFlags::Presentation );
    if ( bValidate )
    {
        const FRHIExpected Owned = State->ValidateObject( InQueue, ERHIValidationObjectKind::Queue );
        if ( not Owned )
        {
            return Owned;
        }
        if ( InImage.ImageIndex >= Images.size() or not InImage.Image or not Acquired[InImage.ImageIndex] or
             InImage.Image.Get() != Images[InImage.ImageIndex].Get() )
        {
            return State->GetReporter()->Reject( ERHIValidationMessageCode::InvalidPresentation, ERHIErrorCondition::Presentation,
                                                 "Acquired image token is stale or already presented", this );
        }
    }
    FRHIAcquiredImage Unwrapped = InImage;
    Unwrapped.Image             = UnwrapRHIShared( InImage.Image );
    return Underlying->Present( *UnwrapRHI( &InQueue ), Unwrapped, UnwrapRHI( InRenderComplete ) )
        .Inspect( [this, &InImage] () noexcept
    {
        if ( InImage.ImageIndex < Acquired.size() )
        {
            Acquired[InImage.ImageIndex] = false;
        }
    } );
}

Lumen::RHI::FRHIExpected Lumen::RHI::FRHIValidationSwapchain::Resize ( const FRHIExtent3D &InExtent ) noexcept
{
    if ( State->GetReporter()->GetDesc().IsEnabled( ERHIValidationFlags::Presentation ) )
    {
        for ( const Bool bAcquired : Acquired )
        {
            if ( bAcquired )
            {
                return State->GetReporter()->Reject( ERHIValidationMessageCode::InvalidPresentation,
                                                     ERHIErrorCondition::Presentation, "Cannot resize while an image is acquired",
                                                     this );
            }
        }
    }
    return Underlying->Resize( InExtent )
        .Inspect( [this] () noexcept
    {
        RebuildImages();
    } );
}

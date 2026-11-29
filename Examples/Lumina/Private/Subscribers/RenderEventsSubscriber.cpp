/**
 * @file RenderEventsSubscriber.cpp
 * @brief Implements render event forwarding for Lumina.
 */

#include <Launch/LaunchError.hpp>

#include <Subscribers/IngressResult.hpp>
#include <Subscribers/RenderEventsSubscriber.hpp>

/**
 * Public
 */

Lumen::FLuminaRenderEventsSubscriber::FLuminaRenderEventsSubscriber ( FOrbitController &InOrbit,
                                                                      FLuminaWindowTitle &InTitle ) noexcept
    : Orbit( &InOrbit ), Title( &InTitle )
{
    /* */
}

void Lumen::FLuminaRenderEventsSubscriber::Subscribe ( Launch::IRenderService &InRenderer ) noexcept
{
    StatusSubscription = InRenderer.OnStatus().Subscribe<&FLuminaRenderEventsSubscriber::OnStatus>( this );
    ResizeSubscription = InRenderer.OnResized().Subscribe<&FLuminaRenderEventsSubscriber::OnResized>( this );
}

void Lumen::FLuminaRenderEventsSubscriber::Unsubscribe () noexcept
{
    StatusSubscription.Reset();
    ResizeSubscription.Reset();
}

void Lumen::FLuminaRenderEventsSubscriber::OnStatus ( const FRenderFrameStatus &InStatus ) noexcept
{
    if ( Title != nullptr )
    {
        Title->Update( InStatus.ExtensionFrameCount );
    }
}

void Lumen::FLuminaRenderEventsSubscriber::OnResized ( const Maths::FVec2i InExtent ) noexcept
{
    if ( InExtent.X <= 0 or InExtent.Y <= 0 )
    {
        return;
    }
    Internal::LogIngressResult( Orbit->Resize( static_cast<Float32>( InExtent.X ) / static_cast<Float32>( InExtent.Y ) ) );
}

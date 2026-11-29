/**
 * @file RenderEventsSubscriber.cpp
 * @brief Implements render event forwarding for Lumina.
 */

#include <Subscribers/RenderEventsSubscriber.hpp>

/**
 * Public
 */

Lumen::FLuminaRenderEventsSubscriber::FLuminaRenderEventsSubscriber ( AOrbitCameraActor &InCamera,
                                                                      FLuminaWindowTitle &InTitle ) noexcept
    : Camera( &InCamera ), Title( &InTitle )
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
    if ( Camera == nullptr or InExtent.X <= 0 or InExtent.Y <= 0 )
    {
        return;
    }
    static_cast<void>( Camera->ApplyResize( static_cast<Float32>( InExtent.X ) / static_cast<Float32>( InExtent.Y ) ) );
}

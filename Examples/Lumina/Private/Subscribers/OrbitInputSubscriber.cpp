/**
 * @file OrbitInputSubscriber.cpp
 * @brief Implements input-to-camera translation for the orbital camera.
 */

#include <Subscribers/OrbitInputSubscriber.hpp>

#include <Templates/Unexpected.hpp>

/**
 * Public
 */

void Lumen::FLuminaOrbitInputSubscriber::Bind ( Launch::IInputService &InInput, AOrbitCameraActor &InCamera ) noexcept
{
    Camera = &InCamera;

    Subscriptions[0] = InInput.OnMouseDown().Subscribe<&FLuminaOrbitInputSubscriber::OnMouseDown>( this );
    Subscriptions[1] = InInput.OnMouseUp().Subscribe<&FLuminaOrbitInputSubscriber::OnMouseUp>( this );
    Subscriptions[2] = InInput.OnMouseDoubleClick().Subscribe<&FLuminaOrbitInputSubscriber::OnMouseDoubleClick>( this );
    Subscriptions[3] = InInput.OnMouseMove().Subscribe<&FLuminaOrbitInputSubscriber::OnMouseMove>( this );
    Subscriptions[4] = InInput.OnMouseWheel().Subscribe<&FLuminaOrbitInputSubscriber::OnMouseWheel>( this );
    Subscriptions[5] = InInput.OnKeyDown().Subscribe<&FLuminaOrbitInputSubscriber::OnKeyDown>( this );
}

void Lumen::FLuminaOrbitInputSubscriber::Unbind () noexcept
{
    for ( FSubscription &Subscription : Subscriptions )
    {
        Subscription.Reset();
    }
    Camera     = nullptr;
    bDragging  = false;
    LastMouseX = 0;
    LastMouseY = 0;
}

void Lumen::FLuminaOrbitInputSubscriber::OnMouseDown ( const EMouseButton::Type InButton ) noexcept
{
    if ( InButton == EMouseButton::Left )
    {
        bDragging = true;
    }
}

void Lumen::FLuminaOrbitInputSubscriber::OnMouseUp ( const EMouseButton::Type InButton ) noexcept
{
    if ( InButton == EMouseButton::Left )
    {
        bDragging = false;
    }
}

void Lumen::FLuminaOrbitInputSubscriber::OnMouseDoubleClick ( const EMouseButton::Type InButton ) noexcept
{
    if ( InButton == EMouseButton::Left and Camera != nullptr )
    {
        static_cast<void>( Camera->ResetCamera() );
    }
}

void Lumen::FLuminaOrbitInputSubscriber::OnMouseMove ( const Int32 InX, const Int32 InY ) noexcept
{
    if ( bDragging and Camera != nullptr )
    {
        static_cast<void>(
            Camera->ApplyDrag( static_cast<Float32>( InX - LastMouseX ), static_cast<Float32>( InY - LastMouseY ) ) );
    }
    LastMouseX = InX;
    LastMouseY = InY;
}

void Lumen::FLuminaOrbitInputSubscriber::OnMouseWheel ( const Int32 InDelta ) noexcept
{
    if ( Camera != nullptr )
    {
        static_cast<void>( Camera->ApplyZoom( static_cast<Float32>( InDelta ) ) );
    }
}

void Lumen::FLuminaOrbitInputSubscriber::OnKeyDown ( const EKeys::Type InKey, const Bool bIsRepeated ) noexcept
{
    if ( InKey == EKeys::R and not bIsRepeated and Camera != nullptr )
    {
        static_cast<void>( Camera->ResetCamera() );
    }
}

/**
 * @file OrbitCameraActor.cpp
 * @brief Implements the Lumina orbital camera actor.
 */

#include <Actor/OrbitCameraActor.hpp>

#include <LogLumina.hpp>

#include <Templates/Unexpected.hpp>

/**
 * Private
 */

namespace
{

/**
 * @brief Reports a camera publication rejected by the ingress journal.
 * @param InResult Result returned by FOrbitController.
 */
void LogIngressResult ( const Lumen::TExpected<void, Lumen::EWorldIngressError> &InResult ) noexcept
{
    if ( not InResult )
    {
        LUMEN_LOG_WARNING( Lumen::LogLumina, "Lumina camera message was rejected: journal error {}.",
                           static_cast<Lumen::UInt32>( InResult.Error() ) );
    }
}

} // namespace

/**
 * Public
 */

Lumen::AOrbitCameraActor::AOrbitCameraActor ( const ActorID InId ) noexcept : AActor( InId )
{
    /* */
}

void Lumen::AOrbitCameraActor::Receive ( const FMessage & ) noexcept
{
    /** INFO: Lumina drives the controller from the game thread; no actor messages are consumed. */
}

Lumen::TExpected<void, Lumen::EOrbitControllerError> Lumen::AOrbitCameraActor::InitializeCamera (
    FWorld &InWorld, FWorldIngressJournal &InJournal, const Float32 InAspectRatio ) noexcept
{
    return Orbit.Initialize( InWorld, InJournal, InAspectRatio );
}

Lumen::TExpected<void, Lumen::EWorldIngressError> Lumen::AOrbitCameraActor::ApplyDrag ( const Float32 InDeltaX,
                                                                                        const Float32 InDeltaY ) noexcept
{
    const TExpected<void, EWorldIngressError> Result = Orbit.Drag( InDeltaX, InDeltaY );
    LogIngressResult( Result );
    return Result;
}

Lumen::TExpected<void, Lumen::EWorldIngressError> Lumen::AOrbitCameraActor::ApplyZoom ( const Float32 InWheelDelta ) noexcept
{
    const TExpected<void, EWorldIngressError> Result = Orbit.Zoom( InWheelDelta );
    LogIngressResult( Result );
    return Result;
}

Lumen::TExpected<void, Lumen::EWorldIngressError> Lumen::AOrbitCameraActor::ResetCamera () noexcept
{
    const TExpected<void, EWorldIngressError> Result = Orbit.Reset();
    LogIngressResult( Result );
    return Result;
}

Lumen::TExpected<void, Lumen::EWorldIngressError> Lumen::AOrbitCameraActor::ApplyResize ( const Float32 InAspectRatio ) noexcept
{
    const TExpected<void, EWorldIngressError> Result = Orbit.Resize( InAspectRatio );
    LogIngressResult( Result );
    return Result;
}

Lumen::ActorID Lumen::AOrbitCameraActor::GetCameraId () const noexcept
{
    return Orbit.GetCameraId();
}

const Lumen::FOrbitCameraState &Lumen::AOrbitCameraActor::GetCameraState () const noexcept
{
    return Orbit.GetState();
}

/**
 * @file OrbitCameraActor.hpp
 * @brief Lumina actor owning the orbital camera state and publications.
 */

#pragma once

#include <Actor/Actor.hpp>
#include <Camera/OrbitController.hpp>

#include <Templates/Expected.hpp>

namespace Lumen
{

/**
 * @class AOrbitCameraActor
 * @brief Owns an FOrbitController and applies Lumina camera commands from the game thread.
 */
class AOrbitCameraActor final : public AActor
{
public:

    explicit AOrbitCameraActor ( ActorID InId ) noexcept;

    void Receive ( const FMessage &InMessage ) noexcept override;

    LUMEN_ACTOR_BODY( AOrbitCameraActor )

public:

    /**
     * @brief Binds the controller to a world and publishes the initial orbital pose.
     * @param InWorld World owning this actor and the camera actor to be spawned.
     * @param InJournal Ingress journal used for frame-safe camera publications.
     * @param InAspectRatio Initial viewport aspect ratio.
     */
    [[nodiscard]] TExpected<void, EOrbitControllerError>
    InitializeCamera ( FWorld &InWorld, FWorldIngressJournal &InJournal, Float32 InAspectRatio ) noexcept;

    /**
     * @brief Applies a screen-space drag delta.
     */
    [[nodiscard]] TExpected<void, EWorldIngressError> ApplyDrag ( Float32 InDeltaX, Float32 InDeltaY ) noexcept;

    /**
     * @brief Applies a mouse-wheel zoom delta.
     */
    [[nodiscard]] TExpected<void, EWorldIngressError> ApplyZoom ( Float32 InWheelDelta ) noexcept;

    /**
     * @brief Restores the initial orbital state.
     */
    [[nodiscard]] TExpected<void, EWorldIngressError> ResetCamera () noexcept;

    /**
     * @brief Rebuilds the camera projection for a new aspect ratio.
     */
    [[nodiscard]] TExpected<void, EWorldIngressError> ApplyResize ( Float32 InAspectRatio ) noexcept;

    /**
     * @return Identifier of the generic camera actor spawned by the controller.
     */
    [[nodiscard]] ActorID GetCameraId () const noexcept;

    /**
     * @return Current orbital state.
     */
    [[nodiscard]] const FOrbitCameraState &GetCameraState () const noexcept;

private:

    FOrbitController Orbit;
};

} // namespace Lumen

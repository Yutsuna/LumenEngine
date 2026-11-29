/**
 * @file OrbitInputSubscriber.hpp
 * @brief Input subscription adapter driving the Lumina orbital camera controller.
 */

#pragma once

#include <Camera/OrbitController.hpp>
#include <Delegates/MulticastDelegate.hpp>
#include <Services/InputService.hpp>

#include <Templates/Array.hpp>
#include <Templates/Expected.hpp>

namespace Lumen
{

/**
 * @class FLuminaOrbitInputSubscriber
 * @brief Owns the orbital controller on the game thread and forwards input events to it.
 * @details Kept private to the example: only the composition root wires it.
 */
class FLuminaOrbitInputSubscriber final
{
public:

    FLuminaOrbitInputSubscriber () noexcept = default;

    /**
     * @brief Binds the orbital controller to a world and its ingress journal.
     * @param InWorld World owning the camera actor to be spawned.
     * @param InJournal Ingress journal used for frame-safe camera publications.
     * @param InAspectRatio Initial viewport aspect ratio.
     */
    [[nodiscard]] TExpected<void, EOrbitControllerError>
    InitializeOrbit ( FWorld &InWorld, FWorldIngressJournal &InJournal, Float32 InAspectRatio ) noexcept;

    /**
     * @brief Subscribes to every input event used by the orbital camera.
     * @param InInput Input service publishing game-thread events.
     */
    void Bind ( Launch::IInputService &InInput ) noexcept;

    /**
     * @brief Releases all subscriptions and resets the drag state.
     */
    void Unbind () noexcept;

    /**
     * @return Orbital controller driven by the input callbacks.
     */
    [[nodiscard]] FOrbitController &GetOrbit () noexcept;

private:

    void OnMouseDown ( EMouseButton::Type InButton ) noexcept;
    void OnMouseUp ( EMouseButton::Type InButton ) noexcept;
    void OnMouseDoubleClick ( EMouseButton::Type InButton ) noexcept;
    void OnMouseMove ( Int32 InX, Int32 InY ) noexcept;
    void OnMouseWheel ( Int32 InDelta ) noexcept;
    void OnKeyDown ( EKeys::Type InKey, Bool bIsRepeated ) noexcept;

private:

    FOrbitController Orbit;
    TArray<FSubscription, 6ULL> Subscriptions;
    Int32 LastMouseX = 0;
    Int32 LastMouseY = 0;
    Bool bDragging   = false;
};

} // namespace Lumen

/**
 * @file OrbitInputSubscriber.hpp
 * @brief Input subscription adapter for the Lumina orbital camera.
 */

#pragma once

#include <Actor/OrbitCameraActor.hpp>
#include <Delegates/MulticastDelegate.hpp>
#include <Services/InputService.hpp>

#include <Templates/Array.hpp>

namespace Lumen
{

/**
 * @class FLuminaOrbitInputSubscriber
 * @brief Subscribes to input events and forwards commands to the orbital camera actor.
 * @details Kept private to the example: only the composition root wires it.
 */
class FLuminaOrbitInputSubscriber final
{
public:

    FLuminaOrbitInputSubscriber () noexcept = default;

    /**
     * @brief Subscribes to every input event used by the orbital camera.
     * @param InInput Input service publishing game-thread events.
     * @param InCamera Orbital camera actor receiving the commands.
     */
    void Bind ( Launch::IInputService &InInput, AOrbitCameraActor &InCamera ) noexcept;

    /**
     * @brief Releases all subscriptions and resets the drag state.
     */
    void Unbind () noexcept;

private:

    void OnMouseDown ( EMouseButton::Type InButton ) noexcept;
    void OnMouseUp ( EMouseButton::Type InButton ) noexcept;
    void OnMouseDoubleClick ( EMouseButton::Type InButton ) noexcept;
    void OnMouseMove ( Int32 InX, Int32 InY ) noexcept;
    void OnMouseWheel ( Int32 InDelta ) noexcept;
    void OnKeyDown ( EKeys::Type InKey, Bool bIsRepeated ) noexcept;

private:

    AOrbitCameraActor *Camera = nullptr;
    TArray<FSubscription, 6ULL> Subscriptions;
    Int32 LastMouseX = 0;
    Int32 LastMouseY = 0;
    Bool bDragging   = false;
};

} // namespace Lumen

/**
 * @file RenderEventsSubscriber.hpp
 * @brief Render service subscription adapter for Lumina presentation and camera.
 */

#pragma once

#include <Camera/OrbitController.hpp>
#include <Delegates/MulticastDelegate.hpp>
#include <Presentation/WindowTitle.hpp>
#include <Services/RenderService.hpp>

namespace Lumen
{

/**
 * @class FLuminaRenderEventsSubscriber
 * @brief Forwards render status and resize events to the title and orbital controller.
 */
class FLuminaRenderEventsSubscriber final
{
public:

    FLuminaRenderEventsSubscriber ( FOrbitController &InOrbit, FLuminaWindowTitle &InTitle ) noexcept;

    /**
     * @brief Subscribes to render status and resize events.
     */
    void Subscribe ( Launch::IRenderService &InRenderer ) noexcept;

    /**
     * @brief Releases the status and resize subscriptions.
     */
    void Unsubscribe () noexcept;

private:

    void OnStatus ( const FRenderFrameStatus &InStatus ) noexcept;
    void OnResized ( Maths::FVec2i InExtent ) noexcept;

private:

    FOrbitController *Orbit   = nullptr;
    FLuminaWindowTitle *Title = nullptr;
    FSubscription StatusSubscription;
    FSubscription ResizeSubscription;
};

} // namespace Lumen

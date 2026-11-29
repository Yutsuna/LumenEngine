/**
 * @file InputService.hpp
 * @brief Backend-neutral keyboard and mouse subscriptions.
 */

#pragma once

#include <Delegates/MulticastDelegate.hpp>
#include <Generic/GenericApplicationInput.hpp>
#include <RuntimeExport.hpp>

namespace Lumen
{

namespace Launch
{

    /**
     * @class IInputService
     * @brief Publishes keyboard and mouse values on the game thread.
     */
    class RUNTIME_EXPORT IInputService
    {
    public:

        using FKeyEvent         = TMulticastDelegate<EKeys::Type, Bool>;
        using FMouseButtonEvent = TMulticastDelegate<EMouseButton::Type>;
        using FMouseMoveEvent   = TMulticastDelegate<Int32, Int32>;
        using FMouseWheelEvent  = TMulticastDelegate<Int32>;

        virtual ~IInputService () noexcept = default;

    public:

        [[nodiscard]] virtual FKeyEvent &OnKeyDown () noexcept                  = 0;
        [[nodiscard]] virtual FKeyEvent &OnKeyUp () noexcept                    = 0;
        [[nodiscard]] virtual FMouseButtonEvent &OnMouseDown () noexcept        = 0;
        [[nodiscard]] virtual FMouseButtonEvent &OnMouseUp () noexcept          = 0;
        [[nodiscard]] virtual FMouseButtonEvent &OnMouseDoubleClick () noexcept = 0;
        [[nodiscard]] virtual FMouseMoveEvent &OnMouseMove () noexcept          = 0;
        [[nodiscard]] virtual FMouseWheelEvent &OnMouseWheel () noexcept        = 0;
    };

} // namespace Launch

} // namespace Lumen

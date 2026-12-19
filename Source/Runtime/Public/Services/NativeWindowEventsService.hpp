/**
 * @file NativeWindowEventsService.hpp
 * @brief Native window creation and resize topics using AppCore contracts directly.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Generic/GenericWindowDescription.hpp>
#include <Memory/SharedPtr.hpp>

namespace Lumen
{

class FGenericWindow;

namespace Topics
{

    namespace NativeWindow
    {

        /** @brief Request to create a native window from its AppCore description. */
        inline constexpr Runtime::TBusRequestTopic<TSharedRef<FGenericWindowDescription>, TSharedPtr<FGenericWindow>> Create{
            .Name = "NativeWindow.Create",
        };

        /** @brief Notification that a native window has been resized. */
        inline constexpr Runtime::TBusEventTopic<const FGenericWindow *> Resized{ .Name = "NativeWindow.Resized" };

        /** @brief Notification that logical size, drawable size or content scale changed. */
        inline constexpr Runtime::TBusEventTopic<const FGenericWindow *> MetricsChanged{ .Name = "NativeWindow.MetricsChanged" };

    } // namespace NativeWindow

} // namespace Topics

} // namespace Lumen

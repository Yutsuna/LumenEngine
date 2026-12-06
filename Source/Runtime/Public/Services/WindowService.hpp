/**
 * @file WindowService.hpp
 * @brief Window state uses the shared native handle contract directly.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <HAL/NativeWindowHandles.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

namespace Topics
{

    namespace Window
    {

        /** @brief Latest native handles and drawable extent; absent in headless runs. */
        inline constexpr Runtime::TBusTopic<FNativeWindowHandles> State{ .Name      = "Window.State",
                                                                         .Retention = Runtime::EBusTopicRetention::Latest };

        /** @brief Set title request topic. The only possible failure is transport (NoResponder in headless). */
        inline constexpr Runtime::TBusRequestTopic<FStringView, void> SetTitle{ .Name = "Window.SetTitle" };

    } // namespace Window

} // namespace Topics

} // namespace Lumen

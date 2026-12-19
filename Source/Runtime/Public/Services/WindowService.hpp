/**
 * @file WindowService.hpp
 * @brief Window state uses the shared native handle contract directly.
 */

#pragma once

#include <Engine/EngineBus.hpp>
#include <Generic/GenericWindow.hpp>
#include <HAL/NativeWindowHandles.hpp>
#include <String/StringView.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

namespace Lumen
{

/** @brief Builds a 2D drawable extent (depth always 1) from a window client size. */
[[nodiscard]] FRenderExtent3D MakeWindowExtent ( const UInt32 InWidth, const UInt32 InHeight ) noexcept;

namespace Topics
{

    namespace Window
    {

        /** @brief Latest native handles and drawable extent; absent in headless runs. */
        inline constexpr Runtime::TBusEventTopic<FNativeWindowHandles> State{ .Name      = "Window.State",
                                                                              .Retention = Runtime::EBusTopicRetention::Latest };

        /** @brief Latest logical size, physical drawable size and OS content scale; absent in headless runs. */
        inline constexpr Runtime::TBusEventTopic<FGenericWindowMetrics> Metrics{
            .Name = "Window.Metrics", .Retention = Runtime::EBusTopicRetention::Latest };

        /**
         * @brief Latest drawable extent by value; absent in headless runs.
         * @details Domain payload for clients that only need the size (aspect, render extent):
         *          no native handle crosses the bus. The native State topic stays for the
         *          renderer provider, which forwards the handles to its backend.
         */
        inline constexpr Runtime::TBusEventTopic<FRenderExtent3D> Extent{ .Name      = "Window.Extent",
                                                                          .Retention = Runtime::EBusTopicRetention::Latest };

        /** @brief Set title request topic. The only possible failure is transport (NoResponder in headless). */
        inline constexpr Runtime::TBusRequestTopic<FStringView, void> SetTitle{ .Name = "Window.SetTitle" };

    } // namespace Window

} // namespace Topics

} // namespace Lumen

#include "Inline/WindowService.inl"

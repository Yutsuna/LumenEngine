/**
 * @file WindowService.hpp
 * @brief Window contract as topics: one retained model, one typed command. No owning handle exposed.
 */

#pragma once

#include <Engine/EngineBus.hpp>

#include <Maths/Vec.hpp>
#include <String/StringView.hpp>
#include <Templates/Optional.hpp>

#include <Generic/GenericNativeWindowHandles.hpp>

#include <RuntimeExport.hpp>

namespace Lumen
{

/**
 * @struct FWindowState
 * @brief Retained model of the window. Withdrawn by the provider when the window is destroyed;
 *        never advertised in headless runs, hence EBusTopicNeed::Optional on the subscriber side.
 */
struct RUNTIME_EXPORT FWindowState
{
    Maths::FVec2i Extent{};
    TOptional<FNativeWindowHandles> NativeHandles;
};

namespace Topics
{

    /**
     * @namespace Window
     * @brief Window contract as topics.
     */
    namespace Window
    {

        /** @brief Window state topic. */
        inline constexpr Runtime::TBusTopic<FWindowState> State{ .Name      = "Window.State",
                                                                 .Retention = Runtime::EBusTopicRetention::Latest };

        /** @brief Set title request topic. The only possible failure is transport (NoResponder in headless). */
        inline constexpr Runtime::TBusRequestTopic<FStringView, void> SetTitle{ .Name = "Window.SetTitle" };

    } // namespace Window

} // namespace Topics

} // namespace Lumen

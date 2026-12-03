/**
 * @file NativeWindowEventsService.hpp
 * @brief Internal application<->window contract as topics.
 */

#pragma once

#include <Maths/Vec.hpp>
#include <Memory/SharedPtr.hpp>
#include <String/StringView.hpp>

#include <Engine/EngineBus.hpp>

namespace Lumen
{

class FGenericWindow;

/**
 * @struct FNativeWindowDesc
 * @brief Inputs for native window creation, handled by the application provider.
 */
struct FNativeWindowDesc
{
    FStringView Title;
    Maths::FVec2i Extent
};

/**
 * @struct FNativeWindowResized
 * @brief Raw platform resize; subscribers filter by window identity.
 */
struct FNativeWindowResized
{
    const FGenericWindow *Window = nullptr;
};

namespace Topics
{

    /**
     * @namespace NativeWindow
     * @brief Internal native window topics.
     */
    namespace NativeWindow
    {

        /** @brief Request topic for creating a native window. */
        inline constexpr Runtime::TBusRequestTopic<FNativeWindowDesc, TSharedPtr<FGenericWindow>> Create{
            .Name = "NativeWindow.Create" };

        /** @brief Topic for native window resize events. */
        inline constexpr Runtime::TBusTopic<FNativeWindowResized> Resized{ .Name = "NativeWindow.Resized" };

    } // namespace NativeWindow

} // namespace Topics

} // namespace Lumen

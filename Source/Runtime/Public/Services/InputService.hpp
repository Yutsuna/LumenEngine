/**
 * @file InputService.hpp
 * @brief Input contract as topics: the only input channel, published on the game thread.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Generic/GenericApplicationInput.hpp>

#include <Engine/EngineBus.hpp>

namespace Lumen
{

/**
 * INFO: Event topics published by the application provider while pumping platform messages.
 */

/**
 * @struct FInputKeyDown
 * @brief Data structure for key down events.
 */
struct FInputKeyDown
{
    EKeys::Type Key;
    Bool bIsRepeated = false;
};

/**
 * @struct FInputKeyUp
 * @brief Data structure for key up events.
 */
struct FInputKeyUp
{
    EKeys::Type Key;
    Bool bIsRepeated = false;
};

/**
 * @struct FInputMouseDown
 * @brief Data structure for mouse down events.
 */
struct FInputMouseDown
{
    EMouseButton::Type Button;
};

/**
 * @struct FInputMouseUp
 * @brief Data structure for mouse up events.
 */
struct FInputMouseUp
{
    EMouseButton::Type Button;
};

/**
 * @struct FInputMouseDoubleClick
 * @brief Data structure for mouse double click events.
 */
struct FInputMouseDoubleClick
{
    EMouseButton::Type Button;
};

/**
 * @struct FInputMouseMove
 * @brief Data structure for mouse move events.
 */
struct FInputMouseMove
{
    Int32 X      = 0; /**< Absolute position on the X axis. */
    Int32 Y      = 0; /**< Absolute position on the Y axis. */
    Int32 DeltaX = 0; /**< Raw, unscaled displacement on the X axis. */
    Int32 DeltaY = 0; /**< Raw, unscaled displacement on the Y axis. */
};

/**
 * @struct FInputMouseWheel
 * @brief Data structure for mouse wheel events.
 */
struct FInputMouseWheel
{
    Int32 Delta = 0; /**< Raw, unscaled wheel delta. */
};

namespace Topics
{

    /**
     * @namespace Input
     * @brief Input event topics.
     */
    namespace Input
    {

        /** @brief Topic for key down events. */
        inline constexpr Runtime::TBusEventTopic<FInputKeyDown> KeyDown{ .Name = "Input.KeyDown" };

        /** @brief Topic for key up events. */
        inline constexpr Runtime::TBusEventTopic<FInputKeyUp> KeyUp{ .Name = "Input.KeyUp" };

        /** @brief Topic for mouse down events. */
        inline constexpr Runtime::TBusEventTopic<FInputMouseDown> MouseDown{ .Name = "Input.MouseDown" };

        /** @brief Topic for mouse up events. */
        inline constexpr Runtime::TBusEventTopic<FInputMouseUp> MouseUp{ .Name = "Input.MouseUp" };

        /** @brief Topic for mouse double click events. */
        inline constexpr Runtime::TBusEventTopic<FInputMouseDoubleClick> MouseDoubleClick{ .Name = "Input.MouseDoubleClick" };

        /** @brief Topic for mouse move events. */
        inline constexpr Runtime::TBusEventTopic<FInputMouseMove> MouseMove{ .Name = "Input.MouseMove" };

        /** @brief Topic for mouse wheel events. */
        inline constexpr Runtime::TBusEventTopic<FInputMouseWheel> MouseWheel{ .Name = "Input.MouseWheel" };

    } // namespace Input

} // namespace Topics

} // namespace Lumen

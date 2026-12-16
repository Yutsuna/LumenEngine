/**
 * @file InputService.hpp
 * @brief Input contract as topics: the only input channel, published on the game thread.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Generic/GenericApplicationInput.hpp>

#include <Engine/EngineBus.hpp>
#include <Errors/RuntimeError.hpp>
#include <Memory/Span.hpp>
#include <Services/ServiceOwner.hpp>
#include <String/String.hpp>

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
    EKeys::Type Key;                              /**< Follows the active keyboard layout. */
    EKeys::Type PhysicalKey = EKeys::Unknown;     /**< Layout-independent US-QWERTY position. */
    EModifierKey Modifiers  = EModifierKey::None; /**< None on releases synthesized at focus loss. */
    Bool bIsRepeated        = false;
};

/**
 * @struct FInputKeyUp
 * @brief Data structure for key up events.
 */
struct FInputKeyUp
{
    EKeys::Type Key;                              /**< Follows the active keyboard layout. */
    EKeys::Type PhysicalKey = EKeys::Unknown;     /**< Layout-independent US-QWERTY position. */
    EModifierKey Modifiers  = EModifierKey::None; /**< None on releases synthesized at focus loss. */
    Bool bIsRepeated        = false;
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

/**
 * @struct FInputText
 * @brief One typed Unicode code point; published only while input is captured.
 */
struct FInputText
{
    UInt32 CodePoint = 0U;
};

/**
 * @struct FInputFocusChanged
 * @brief Window keyboard-focus transition, published after any synthetic releases on focus loss.
 */
struct FInputFocusChanged
{
    Bool bFocused = false;
};

/**
 * @struct FInputAxis2D
 * @brief Instantaneous 2D axis value: each component in [-1, +1], opposites cancel, no diagonal normalization.
 */
struct FInputAxis2D final
{
    Float32 X = 0.0F;
    Float32 Y = 0.0F;

    constexpr Bool operator==( const FInputAxis2D & ) const noexcept = default;
};

/**
 * @struct FInputButtonPressed
 * @brief Empty payload of a button action topic: publication means the press edge happened.
 */
struct FInputButtonPressed final
{
    /* */
};

/**
 * @struct FInputAxis2DAction
 * @brief Named axis binding as data; subscribing through FEngineModule registers it with the provider.
 * @details The key spans are borrowed for the subscription call only: the Input provider copies
 *          them into owned, override-resolved storage before the registration reply. The topic
 *          materialized from Name is a Latest event topic carrying FInputAxis2D.
 */
struct FInputAxis2DAction final
{
    FStringView Name;
    TSpan<const EKeys::Type> Left;
    TSpan<const EKeys::Type> Right;
    TSpan<const EKeys::Type> Up;
    TSpan<const EKeys::Type> Down;
};

/**
 * @struct FInputButtonAction
 * @brief Named button binding as data; fires on the press edge of any bound key, repeats filtered.
 */
struct FInputButtonAction final
{
    FStringView Name;
    TSpan<const EKeys::Type> Keys;
};

/**
 * @struct FInputCaptureRequest
 * @brief Request for exclusive input capture; the holder is the calling module.
 */
struct FInputCaptureRequest final
{
    /* */
};

/**
 * @struct FInputCaptureState
 * @brief Who holds input capture, if anyone.
 */
struct FInputCaptureState final
{
    FString Owner; /**< Empty when input is not captured. */
    Bool bCaptured = false;
};

namespace Topics
{

    /**
     * @namespace Input
     * @brief Input topics.
     * @details Capture gates named actions (neutral axes, no button edges) and engine camera
     *          controls, never the raw key and mouse topics: gameplay reading raw input must
     *          honor CaptureChanged itself.
     */
    namespace Input
    {

        /** @brief Topic for key down events. */
        inline constexpr Runtime::TBusEventTopic<FInputKeyDown> KeyDown{ .Name = "Input.KeyDown" };

        /** @brief Topic for key up events. */
        inline constexpr Runtime::TBusEventTopic<FInputKeyUp> KeyUp{ .Name = "Input.KeyUp" };

        /** @brief Topic for typed text; silent while input is not captured. */
        inline constexpr Runtime::TBusEventTopic<FInputText> Text{ .Name = "Input.Text" };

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

        /** @brief Topic for window focus transitions; follows the synthetic releases on focus loss. */
        inline constexpr Runtime::TBusEventTopic<FInputFocusChanged> FocusChanged{ .Name = "Input.FocusChanged" };

        /** @brief Registers one axis action binding (owned copy) for the calling module. */
        inline constexpr Runtime::TBusRequestTopic<FInputAxis2DAction, Runtime::TRuntimeResult<void>> RegisterAxis{
            .Name = "Input.RegisterAxis" };

        /** @brief Registers one button action binding (owned copy) for the calling module. */
        inline constexpr Runtime::TBusRequestTopic<FInputButtonAction, Runtime::TRuntimeResult<void>> RegisterButton{
            .Name = "Input.RegisterButton" };

        /** @brief Releases every action registration of the named module (sent on module stop). */
        inline constexpr Runtime::TBusCommandTopic<FServiceOwnerRelease> UnregisterOwner{ .Name = "Input.UnregisterOwner" };

        /** @brief Gives the calling module exclusive capture; fails naming the current holder. */
        inline constexpr Runtime::TBusRequestTopic<FInputCaptureRequest, Runtime::TRuntimeResult<void>> Capture{
            .Name = "Input.Capture" };

        /** @brief Releases capture when held by the named module, ignored otherwise (also sent on module stop). */
        inline constexpr Runtime::TBusCommandTopic<FServiceOwnerRelease> ReleaseCapture{ .Name = "Input.ReleaseCapture" };

        /** @brief Retained capture state. */
        inline constexpr Runtime::TBusEventTopic<FInputCaptureState> CaptureChanged{
            .Name = "Input.CaptureChanged", .Retention = Runtime::EBusTopicRetention::Latest };

    } // namespace Input

} // namespace Topics

} // namespace Lumen

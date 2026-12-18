/**
 * @file OverlayService.hpp
 * @brief The overlay topics: named layers of 2D geometry composited into one post feature.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineBus.hpp>

#include <Errors/RuntimeError.hpp>

#include <Memory/SharedPtr.hpp>

#include <String/String.hpp>

#include <Templates/Expected.hpp>

#include <UI/FontAtlas.hpp>
#include <UI/OverlayFrame.hpp>

namespace Lumen
{

namespace UI
{

    /**
     * @struct FOverlayLayer
     * @brief Payload of Overlay.SubmitLayer: a named frame that replaces the layer of the same name.
     * @details Layers keep showing the last frame submitted under their name until it is replaced or removed. They
     *          composite by ascending Order (ties keep the order of the first submission): the highest draws on top.
     */
    struct FOverlayLayer final
    {
        FString Name;
        Int32 Order = 0;
        FRenderOverlayFrame Frame;
    };

    /**
     * @struct FOverlayLayerRemoval
     * @brief Payload of Overlay.RemoveLayer.
     */
    struct FOverlayLayerRemoval final
    {
        FString Name;
    };

    /**
     * @struct FOverlayFontRequest
     * @brief Payload of Overlay.AcquireFont.
     */
    struct FOverlayFontRequest final
    {
        /**
         * INFO: Empty means the font configured for the overlay.
         */
        FString FontPath;
    };

    using FOverlayFontResult = TExpected<TSharedPtr<const FFontAtlas>, Runtime::FRuntimeError>;

} // namespace UI

namespace Topics
{

    /**
     * @namespace Overlay
     * @brief Overlay topics.
     */
    namespace Overlay
    {

        /** @brief Shows or replaces one layer; the first layer registers the overlay post feature. */
        inline constexpr Runtime::TBusCommandTopic<UI::FOverlayLayer> SubmitLayer = {
            .Name = "Overlay.SubmitLayer",
        };

        /** @brief Hides one layer; removing the last one unregisters the post feature. */
        inline constexpr Runtime::TBusCommandTopic<UI::FOverlayLayerRemoval> RemoveLayer = {
            .Name = "Overlay.RemoveLayer",
        };

        /**
         * @brief The baked font layers lay their text out with.
         * @details The atlas is immutable and shared: the producer needs its metrics to build a frame the
         *          overlay will draw with that very atlas.
         */
        inline constexpr Runtime::TBusRequestTopic<UI::FOverlayFontRequest, UI::FOverlayFontResult> AcquireFont = {
            .Name = "Overlay.AcquireFont",
        };

    } // namespace Overlay

} // namespace Topics

} // namespace Lumen

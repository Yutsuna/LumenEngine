/**
 * @file DebugDisplayPainter.hpp
 * @brief Draws the debug display as overlay geometry.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/Span.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

#include <UI/ColorTheme.hpp>
#include <UI/OverlayBuilder.hpp>
#include <UI/OverlayFont.hpp>
#include <UI/OverlayFrame.hpp>

#include <View/DebugDisplayText.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @class FDebugDisplayPainter
     * @brief Lays lines out in a box at the top right corner of the window, aligned on its right edge.
     */
    class FDebugDisplayPainter final
    {
    public:

        explicit FDebugDisplayPainter ( const UI::FOverlayFont &InFont ) noexcept;

        /**
         * @brief Draws InLines, the first on top, over a fresh frame kept until the next call.
         * @param InExtent Logical window size.
         */
        [[nodiscard]] const UI::FRenderOverlayFrame &Paint ( TSpan<const FDebugDisplayLine> InLines,
                                                             const FRenderExtent3D &InExtent,
                                                             const UI::FColorTheme &InTheme ) noexcept;

        [[nodiscard]] UInt64 GetFontGeneration () const noexcept;

    private:

        UI::FOverlayBuilder Builder;
    };

} // namespace DevConsole

} // namespace Lumen

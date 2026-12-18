/**
 * @file ConsolePainter.hpp
 * @brief Draws the console as overlay geometry.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

#include <UI/FontAtlas.hpp>
#include <UI/OverlayBuilder.hpp>
#include <UI/OverlayFrame.hpp>

#include <View/ConsoleScrollback.hpp>
#include <View/ConsoleStyle.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @struct FConsoleScene
     * @brief What one frame of the console shows, besides its output.
     */
    struct FConsoleScene final
    {
        FRenderExtent3D Extent{};
        Float32 Opening = 1.0F; /**< The part of the curtain that shows, from zero to one. */
        FStringView Prompt{};
        FStringView Input{};                /**< The text being typed, one or several lines. */
        USize CaretOffset  = 0ULL;          /**< In bytes of Input. */
        Bool bCaretVisible = true;          /**< Off half of the time: the caret blinks. */
        TSpan<const FString> Suggestions{}; /**< What Tab listed; empty shows no box. */
    };

    /**
     * @class FConsolePainter
     * @brief Lays a console scene out, from top to bottom: the output, the input line, then the box of suggestions.
     */
    class FConsolePainter final
    {
    public:

        explicit FConsolePainter ( TSharedPtr<const UI::FFontAtlas> InFont, FConsoleStyle InStyle = MakeConsoleStyle() ) noexcept;

        /**
         * @brief Draws InScene over a fresh frame, kept until the next call.
         * @param InScene What to draw.
         * @param InOutScrollback Resized to the room the input line leaves it, then drawn.
         */
        [[nodiscard]] const UI::FRenderOverlayFrame &Paint ( const FConsoleScene &InScene,
                                                             FConsoleScrollback &InOutScrollback ) noexcept;

    private:

        /**
         * @struct FInputRows
         * @brief The input text wrapped beside its prompt, reduced to the rows that fit around the caret.
         */
        struct FInputRows final
        {
            TVector<FStringView> Rows;
            USize FirstRow    = 0ULL; /**< The first row shown. */
            USize ShownRows   = 1ULL;
            USize CaretRow    = 0ULL; /**< Among Rows. */
            USize CaretColumn = 0ULL;
        };

        [[nodiscard]] static FInputRows LayOutInput ( const FConsoleScene &InScene, USize InColumns, USize InMaxRows ) noexcept;

        void PaintOutput ( const FConsoleScrollback &InScrollback, const FRenderExtent3D &InExtent, Float32 InBottom ) noexcept;

        /** @brief The bar on the right that places the view in the output; nothing while all of it shows. */
        void PaintScrollBar ( const FConsoleScrollback &InScrollback, Float32 InRight, Float32 InTop, Float32 InBottom ) noexcept;
        void PaintInput ( const FConsoleScene &InScene, const FInputRows &InRows, Float32 InTop ) noexcept;
        void PaintSuggestions ( const FConsoleScene &InScene, Float32 InTop ) noexcept;

        TSharedPtr<const UI::FFontAtlas> Font;
        FConsoleStyle Style;
        UI::FOverlayBuilder Builder; /**< Declared after the font it measures with. */
    };

} // namespace DevConsole

} // namespace Lumen

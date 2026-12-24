/**
 * @file ConsoleStyle.hpp
 * @brief The console's color roles and layout metrics, derived from a UI theme.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Maths/Color.hpp>

#include <Services/ConsoleService.hpp>

#include <UI/ColorTheme.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @struct FConsoleTheme
     * @brief The console's own color roles, derived from a UI theme.
     */
    struct FConsoleTheme final
    {
        Maths::FColor CurtainTop;    /**< Top of the output curtain. */
        Maths::FColor CurtainBottom; /**< Bottom of the output curtain. */
        Maths::FColor InputTop;      /**< Top of the input strip. */
        Maths::FColor InputBottom;   /**< Bottom of the input strip. */
        Maths::FColor Separator;     /**< Line between output and input. */
        Maths::FColor Suggestion;    /**< Box of suggestions. */
        Maths::FColor ScrollBar;     /**< Scroll thumb. */
        Maths::FColor Accent;        /**< Prompt, own input lines and caret. */
        Maths::FColor AccentEnd;     /**< Right end of the accent edge. */
        Maths::FColor Text;          /**< Result and input text. */
        Maths::FColor Muted;         /**< Log lines. */
        Maths::FColor Error;         /**< Error lines. */
    };

    /**
     * @struct FConsoleMetrics
     * @brief The console's layout metrics, in logical UI units unless stated otherwise.
     */
    struct FConsoleMetrics final
    {
        Float32 CurtainShare    = 0.4F; /**< Of the height of the window. */
        Float32 Margin          = 8.0F;
        Float32 EdgeHeight      = 2.0F;
        Float32 CaretWidth      = 2.0F;
        Float32 BarWidth        = 4.0F;
        Float32 SeparatorHeight = 1.0F;
        Float32 SuggestionBar   = 2.0F;
        USize MaxSuggestionRows = 12ULL; /**< The most candidates the box names; it counts the others. */
    };

    /**
     * @struct FConsoleStyle
     * @brief Everything that decides how the console looks: colors and layout metrics.
     */
    struct FConsoleStyle final
    {
        FConsoleTheme Theme;
        FConsoleMetrics Metrics;
    };

    /**
     * @brief Builds the console style for InTheme.
     * @param InTheme The UI theme whose semantic roles become the console colors; Catppuccin Mocha by default.
     */
    [[nodiscard]] FConsoleStyle MakeConsoleStyle ( const UI::FColorTheme &InTheme = UI::Themes::CatppuccinMocha ) noexcept;

    /** @brief The UI theme the flavor names; an out-of-range value keeps the default. */
    [[nodiscard]] const UI::FColorTheme &ResolveConsoleTheme ( EConsoleTheme InTheme ) noexcept;

} // namespace DevConsole

} // namespace Lumen

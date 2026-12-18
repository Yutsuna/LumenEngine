/**
 * @file Theme.hpp
 * @brief Semantic UI color roles and the built-in themes.
 */

#pragma once

#include <Maths/Color.hpp>

#include <UI/ColorPalette.hpp>

namespace Lumen
{

namespace UI
{

    /**
     * @struct FTheme
     * @brief Semantic color roles a UI surface draws with.
     * @details Widgets name roles rather than palette entries, so a theme can come from any palette, including one a
     *          game defines itself. Straight RGBA in [0, 1].
     */
    struct FTheme final
    {
        Maths::FColor Background;      /**< Main backdrop. */
        Maths::FColor BackgroundAlt;   /**< Secondary backdrop, one step from Background. */
        Maths::FColor BackgroundDeep;  /**< Deepest backdrop. */
        Maths::FColor Surface;         /**< Floating panels. */
        Maths::FColor Border;          /**< Separators and outlines. */
        Maths::FColor Control;         /**< Scroll bars and other controls. */
        Maths::FColor Accent;          /**< Primary emphasis. */
        Maths::FColor AccentSecondary; /**< Secondary emphasis beside Accent. */
        Maths::FColor Text;            /**< Main text. */
        Maths::FColor TextMuted;       /**< Secondary text. */
        Maths::FColor Error;           /**< Errors. */
        Maths::FColor Warning;         /**< Warnings. */
        Maths::FColor Success;         /**< Successes. */
    };

    namespace Themes
    {

        /** @brief Maps a Catppuccin palette onto the semantic roles. */
        [[nodiscard]] constexpr FTheme MakeCatppuccinTheme ( const FCatppuccinPalette &InPalette ) noexcept
        {
            return {
                .Background      = InPalette.Base,
                .BackgroundAlt   = InPalette.Mantle,
                .BackgroundDeep  = InPalette.Crust,
                .Surface         = InPalette.Surface0,
                .Border          = InPalette.Surface1,
                .Control         = InPalette.Surface2,
                .Accent          = InPalette.Mauve,
                .AccentSecondary = InPalette.Blue,
                .Text            = InPalette.Text,
                .TextMuted       = InPalette.Overlay1,
                .Error           = InPalette.Red,
                .Warning         = InPalette.Yellow,
                .Success         = InPalette.Green,
            };
        }

        /** @brief Catppuccin Latte: light backdrop, dark text. */
        inline constexpr FTheme CatppuccinLatte = MakeCatppuccinTheme( Catppuccin::Latte );

        /** @brief Catppuccin Frappe: the lightest dark flavor. */
        inline constexpr FTheme CatppuccinFrappe = MakeCatppuccinTheme( Catppuccin::Frappe );

        /** @brief Catppuccin Macchiato: the middle dark flavor. */
        inline constexpr FTheme CatppuccinMacchiato = MakeCatppuccinTheme( Catppuccin::Macchiato );

        /** @brief Catppuccin Mocha: the darkest flavor and the default. */
        inline constexpr FTheme CatppuccinMocha = MakeCatppuccinTheme( Catppuccin::Mocha );

    } // namespace Themes

} // namespace UI

} // namespace Lumen

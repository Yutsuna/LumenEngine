/**
 * @file ColorTheme.inl
 * @brief Inline implementation of the color theme.
 */

#pragma once

#include <UI/ColorTheme.hpp>

/**
 * Public
 */

constexpr Lumen::UI::FColorTheme Lumen::UI::Themes::MakeCatppuccinTheme ( const FCatppuccinPalette &InPalette ) noexcept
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

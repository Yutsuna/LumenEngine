/**
 * @file ConsoleStyle.cpp
 * @brief Console style derivation from a UI theme.
 */

#include <View/ConsoleStyle.hpp>

/**
 * Private
 */

namespace
{

/** @brief Opacity of the surfaces layered over the game image, so the world still shows through. */
inline constexpr Lumen::Float32 CurtainTopAlpha    = 0.94F;
inline constexpr Lumen::Float32 CurtainBottomAlpha = 0.96F;
inline constexpr Lumen::Float32 InputTopAlpha      = 0.96F;
inline constexpr Lumen::Float32 InputBottomAlpha   = 0.97F;
inline constexpr Lumen::Float32 SeparatorAlpha     = 0.70F;
inline constexpr Lumen::Float32 SuggestionAlpha    = 0.96F;
inline constexpr Lumen::Float32 ScrollBarAlpha     = 0.90F;

} // namespace

/**
 * Public
 */

Lumen::DevConsole::FConsoleStyle Lumen::DevConsole::MakeConsoleStyle ( const UI::FColorTheme &InTheme ) noexcept
{
    FConsoleStyle Style;
    Style.Theme.CurtainTop    = InTheme.Background.WithAlpha( CurtainTopAlpha );
    Style.Theme.CurtainBottom = InTheme.BackgroundAlt.WithAlpha( CurtainBottomAlpha );
    Style.Theme.InputTop      = InTheme.BackgroundAlt.WithAlpha( InputTopAlpha );
    Style.Theme.InputBottom   = InTheme.BackgroundDeep.WithAlpha( InputBottomAlpha );
    Style.Theme.Separator     = InTheme.Border.WithAlpha( SeparatorAlpha );
    Style.Theme.Suggestion    = InTheme.Surface.WithAlpha( SuggestionAlpha );
    Style.Theme.ScrollBar     = InTheme.Control.WithAlpha( ScrollBarAlpha );
    Style.Theme.Accent        = InTheme.Accent;
    Style.Theme.AccentEnd     = InTheme.AccentSecondary;
    Style.Theme.Text          = InTheme.Text;
    Style.Theme.Muted         = InTheme.TextMuted;
    Style.Theme.Error         = InTheme.Error;
    return Style;
}

/* */

const Lumen::UI::FColorTheme &Lumen::DevConsole::ResolveConsoleTheme ( const EConsoleTheme InTheme ) noexcept
{
    switch ( InTheme )
    {
    case EConsoleTheme::Latte:
        return UI::Themes::CatppuccinLatte;
    case EConsoleTheme::Frappe:
        return UI::Themes::CatppuccinFrappe;
    case EConsoleTheme::Macchiato:
        return UI::Themes::CatppuccinMacchiato;
    case EConsoleTheme::Mocha:
        break;
    }
    return UI::Themes::CatppuccinMocha;
}

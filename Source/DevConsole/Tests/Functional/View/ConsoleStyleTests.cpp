/**
 * @file ConsoleStyleTests.cpp
 * @brief Derivation of the console style from a UI theme.
 */

#include <Tests/UnitTest.hpp>
#include <UI/ColorPalette.hpp>
#include <UI/ColorTheme.hpp>
#include <View/ConsoleStyle.hpp>

namespace Lumen
{

LUMEN_TEST( ConsoleStyle, DerivesEveryRoleFromTheUiTheme )
{
    const UI::FColorTheme &Theme               = UI::Themes::CatppuccinMocha;
    const DevConsole::FConsoleStyle Style = DevConsole::MakeConsoleStyle( Theme );

    LUMEN_CHECK_TRUE( Style.Theme.CurtainTop == Theme.Background.WithAlpha( 0.94F ) );
    LUMEN_CHECK_TRUE( Style.Theme.CurtainBottom == Theme.BackgroundAlt.WithAlpha( 0.96F ) );
    LUMEN_CHECK_TRUE( Style.Theme.InputTop == Theme.BackgroundAlt.WithAlpha( 0.96F ) );
    LUMEN_CHECK_TRUE( Style.Theme.InputBottom == Theme.BackgroundDeep.WithAlpha( 0.97F ) );
    LUMEN_CHECK_TRUE( Style.Theme.Separator == Theme.Border.WithAlpha( 0.70F ) );
    LUMEN_CHECK_TRUE( Style.Theme.Suggestion == Theme.Surface.WithAlpha( 0.96F ) );
    LUMEN_CHECK_TRUE( Style.Theme.ScrollBar == Theme.Control.WithAlpha( 0.90F ) );
    LUMEN_CHECK_TRUE( Style.Theme.Accent == Theme.Accent );
    LUMEN_CHECK_TRUE( Style.Theme.AccentEnd == Theme.AccentSecondary );
    LUMEN_CHECK_TRUE( Style.Theme.Text == Theme.Text );
    LUMEN_CHECK_TRUE( Style.Theme.Muted == Theme.TextMuted );
    LUMEN_CHECK_TRUE( Style.Theme.Error == Theme.Error );
}

LUMEN_TEST( ConsoleStyle, DefaultsToCatppuccinMochaAndKeepsItsMetrics )
{
    const DevConsole::FConsoleStyle Style = DevConsole::MakeConsoleStyle();
    LUMEN_CHECK_TRUE( Style.Theme.CurtainTop == UI::Catppuccin::Mocha.Base.WithAlpha( 0.94F ) );
    LUMEN_CHECK_TRUE( Style.Theme.Accent == UI::Catppuccin::Mocha.Mauve );
    LUMEN_CHECK_TRUE( Style.Theme.Text == UI::Catppuccin::Mocha.Text );

    LUMEN_CHECK_EQ( Style.Metrics.CurtainShare, 0.4F );
    LUMEN_CHECK_EQ( Style.Metrics.Margin, 8.0F );
    LUMEN_CHECK_EQ( Style.Metrics.EdgeHeight, 2.0F );
    LUMEN_CHECK_EQ( Style.Metrics.CaretWidth, 2.0F );
    LUMEN_CHECK_EQ( Style.Metrics.BarWidth, 4.0F );
    LUMEN_CHECK_EQ( Style.Metrics.SeparatorHeight, 1.0F );
    LUMEN_CHECK_EQ( Style.Metrics.SuggestionBar, 2.0F );
    LUMEN_CHECK_EQ( Style.Metrics.MaxSuggestionRows, 12ULL );
}

LUMEN_TEST( ConsoleStyle, EveryFlavorProducesItsOwnPalette )
{
    const DevConsole::FConsoleStyle Latte     = DevConsole::MakeConsoleStyle( UI::Themes::CatppuccinLatte );
    const DevConsole::FConsoleStyle Frappe    = DevConsole::MakeConsoleStyle( UI::Themes::CatppuccinFrappe );
    const DevConsole::FConsoleStyle Macchiato = DevConsole::MakeConsoleStyle( UI::Themes::CatppuccinMacchiato );
    const DevConsole::FConsoleStyle Mocha     = DevConsole::MakeConsoleStyle( UI::Themes::CatppuccinMocha );

    LUMEN_CHECK_TRUE( Latte.Theme.CurtainTop == UI::Catppuccin::Latte.Base.WithAlpha( 0.94F ) );
    LUMEN_CHECK_TRUE( Frappe.Theme.CurtainTop == UI::Catppuccin::Frappe.Base.WithAlpha( 0.94F ) );
    LUMEN_CHECK_TRUE( Macchiato.Theme.CurtainTop == UI::Catppuccin::Macchiato.Base.WithAlpha( 0.94F ) );
    LUMEN_CHECK_TRUE( Mocha.Theme.CurtainTop == UI::Catppuccin::Mocha.Base.WithAlpha( 0.94F ) );

    LUMEN_CHECK_TRUE( Latte.Theme.Accent == UI::Catppuccin::Latte.Mauve );
    LUMEN_CHECK_TRUE( Frappe.Theme.Accent == UI::Catppuccin::Frappe.Mauve );
    LUMEN_CHECK_TRUE( Macchiato.Theme.Accent == UI::Catppuccin::Macchiato.Mauve );
    LUMEN_CHECK_TRUE( Mocha.Theme.Accent == UI::Catppuccin::Mocha.Mauve );

    /** NOTE: Latte is the light flavor, the three others are dark. */
    LUMEN_CHECK_TRUE( Latte.Theme.CurtainTop.R > 0.5F );
    LUMEN_CHECK_TRUE( Frappe.Theme.CurtainTop.R < 0.5F );
    LUMEN_CHECK_TRUE( Macchiato.Theme.CurtainTop.R < 0.5F );
    LUMEN_CHECK_TRUE( Mocha.Theme.CurtainTop.R < 0.5F );
}

} // namespace Lumen

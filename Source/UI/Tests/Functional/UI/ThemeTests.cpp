/**
 * @file ThemeTests.cpp
 * @brief The Catppuccin palettes and the semantic themes built from them.
 */

#include <Maths/Color.hpp>
#include <Tests/UnitTest.hpp>
#include <UI/ColorPalette.hpp>
#include <UI/ColorTheme.hpp>

namespace Lumen
{

namespace
{

    /**
     *  Compile-time invariants
     */

    static_assert( UI::Catppuccin::Mocha.Base == Maths::FColor::FromHex( 0x1e1e2eU ) );
    static_assert( UI::Catppuccin::Latte.Base == Maths::FColor::FromHex( 0xeff1f5U ) );
    static_assert( UI::Themes::CatppuccinMocha.Background == UI::Catppuccin::Mocha.Base );
    static_assert( UI::Themes::CatppuccinMocha.Accent == UI::Catppuccin::Mocha.Mauve );
    static_assert( UI::Themes::CatppuccinLatte.Text == UI::Catppuccin::Latte.Text );

    void CheckThemeMapping ( const UI::FColorTheme &InTheme, const UI::FCatppuccinPalette &InPalette )
    {
        LUMEN_CHECK_TRUE( InTheme.Background == InPalette.Base );
        LUMEN_CHECK_TRUE( InTheme.BackgroundAlt == InPalette.Mantle );
        LUMEN_CHECK_TRUE( InTheme.BackgroundDeep == InPalette.Crust );
        LUMEN_CHECK_TRUE( InTheme.Surface == InPalette.Surface0 );
        LUMEN_CHECK_TRUE( InTheme.Border == InPalette.Surface1 );
        LUMEN_CHECK_TRUE( InTheme.Control == InPalette.Surface2 );
        LUMEN_CHECK_TRUE( InTheme.Accent == InPalette.Mauve );
        LUMEN_CHECK_TRUE( InTheme.AccentSecondary == InPalette.Blue );
        LUMEN_CHECK_TRUE( InTheme.Text == InPalette.Text );
        LUMEN_CHECK_TRUE( InTheme.TextMuted == InPalette.Overlay1 );
        LUMEN_CHECK_TRUE( InTheme.Error == InPalette.Red );
        LUMEN_CHECK_TRUE( InTheme.Warning == InPalette.Yellow );
        LUMEN_CHECK_TRUE( InTheme.Success == InPalette.Green );
    }

} // namespace

LUMEN_TEST( CatppuccinPalette, LatteMatchesTheSpecification )
{
    const UI::FCatppuccinPalette &Palette = UI::Catppuccin::Latte;
    LUMEN_CHECK_TRUE( Palette.Rosewater == Maths::FColor::FromHex( 0xdc8a78U ) );
    LUMEN_CHECK_TRUE( Palette.Flamingo == Maths::FColor::FromHex( 0xdd7878U ) );
    LUMEN_CHECK_TRUE( Palette.Pink == Maths::FColor::FromHex( 0xea76cbU ) );
    LUMEN_CHECK_TRUE( Palette.Mauve == Maths::FColor::FromHex( 0x8839efU ) );
    LUMEN_CHECK_TRUE( Palette.Red == Maths::FColor::FromHex( 0xd20f39U ) );
    LUMEN_CHECK_TRUE( Palette.Maroon == Maths::FColor::FromHex( 0xe64553U ) );
    LUMEN_CHECK_TRUE( Palette.Peach == Maths::FColor::FromHex( 0xfe640bU ) );
    LUMEN_CHECK_TRUE( Palette.Yellow == Maths::FColor::FromHex( 0xdf8e1dU ) );
    LUMEN_CHECK_TRUE( Palette.Green == Maths::FColor::FromHex( 0x40a02bU ) );
    LUMEN_CHECK_TRUE( Palette.Teal == Maths::FColor::FromHex( 0x179299U ) );
    LUMEN_CHECK_TRUE( Palette.Sky == Maths::FColor::FromHex( 0x04a5e5U ) );
    LUMEN_CHECK_TRUE( Palette.Sapphire == Maths::FColor::FromHex( 0x209fb5U ) );
    LUMEN_CHECK_TRUE( Palette.Blue == Maths::FColor::FromHex( 0x1e66f5U ) );
    LUMEN_CHECK_TRUE( Palette.Lavender == Maths::FColor::FromHex( 0x7287fdU ) );
    LUMEN_CHECK_TRUE( Palette.Text == Maths::FColor::FromHex( 0x4c4f69U ) );
    LUMEN_CHECK_TRUE( Palette.Subtext1 == Maths::FColor::FromHex( 0x5c5f77U ) );
    LUMEN_CHECK_TRUE( Palette.Subtext0 == Maths::FColor::FromHex( 0x6c6f85U ) );
    LUMEN_CHECK_TRUE( Palette.Overlay2 == Maths::FColor::FromHex( 0x7c7f93U ) );
    LUMEN_CHECK_TRUE( Palette.Overlay1 == Maths::FColor::FromHex( 0x8c8fa1U ) );
    LUMEN_CHECK_TRUE( Palette.Overlay0 == Maths::FColor::FromHex( 0x9ca0b0U ) );
    LUMEN_CHECK_TRUE( Palette.Surface2 == Maths::FColor::FromHex( 0xacb0beU ) );
    LUMEN_CHECK_TRUE( Palette.Surface1 == Maths::FColor::FromHex( 0xbcc0ccU ) );
    LUMEN_CHECK_TRUE( Palette.Surface0 == Maths::FColor::FromHex( 0xccd0daU ) );
    LUMEN_CHECK_TRUE( Palette.Base == Maths::FColor::FromHex( 0xeff1f5U ) );
    LUMEN_CHECK_TRUE( Palette.Mantle == Maths::FColor::FromHex( 0xe6e9efU ) );
    LUMEN_CHECK_TRUE( Palette.Crust == Maths::FColor::FromHex( 0xdce0e8U ) );
}

LUMEN_TEST( CatppuccinPalette, FrappeMatchesTheSpecification )
{
    const UI::FCatppuccinPalette &Palette = UI::Catppuccin::Frappe;
    LUMEN_CHECK_TRUE( Palette.Rosewater == Maths::FColor::FromHex( 0xf2d5cfU ) );
    LUMEN_CHECK_TRUE( Palette.Flamingo == Maths::FColor::FromHex( 0xeebebeU ) );
    LUMEN_CHECK_TRUE( Palette.Pink == Maths::FColor::FromHex( 0xf4b8e4U ) );
    LUMEN_CHECK_TRUE( Palette.Mauve == Maths::FColor::FromHex( 0xca9ee6U ) );
    LUMEN_CHECK_TRUE( Palette.Red == Maths::FColor::FromHex( 0xe78284U ) );
    LUMEN_CHECK_TRUE( Palette.Maroon == Maths::FColor::FromHex( 0xea999cU ) );
    LUMEN_CHECK_TRUE( Palette.Peach == Maths::FColor::FromHex( 0xef9f76U ) );
    LUMEN_CHECK_TRUE( Palette.Yellow == Maths::FColor::FromHex( 0xe5c890U ) );
    LUMEN_CHECK_TRUE( Palette.Green == Maths::FColor::FromHex( 0xa6d189U ) );
    LUMEN_CHECK_TRUE( Palette.Teal == Maths::FColor::FromHex( 0x81c8beU ) );
    LUMEN_CHECK_TRUE( Palette.Sky == Maths::FColor::FromHex( 0x99d1dbU ) );
    LUMEN_CHECK_TRUE( Palette.Sapphire == Maths::FColor::FromHex( 0x85c1dcU ) );
    LUMEN_CHECK_TRUE( Palette.Blue == Maths::FColor::FromHex( 0x8caaeeU ) );
    LUMEN_CHECK_TRUE( Palette.Lavender == Maths::FColor::FromHex( 0xbabbf1U ) );
    LUMEN_CHECK_TRUE( Palette.Text == Maths::FColor::FromHex( 0xc6d0f5U ) );
    LUMEN_CHECK_TRUE( Palette.Subtext1 == Maths::FColor::FromHex( 0xb5bfe2U ) );
    LUMEN_CHECK_TRUE( Palette.Subtext0 == Maths::FColor::FromHex( 0xa5adceU ) );
    LUMEN_CHECK_TRUE( Palette.Overlay2 == Maths::FColor::FromHex( 0x949cbbU ) );
    LUMEN_CHECK_TRUE( Palette.Overlay1 == Maths::FColor::FromHex( 0x838ba7U ) );
    LUMEN_CHECK_TRUE( Palette.Overlay0 == Maths::FColor::FromHex( 0x737994U ) );
    LUMEN_CHECK_TRUE( Palette.Surface2 == Maths::FColor::FromHex( 0x626880U ) );
    LUMEN_CHECK_TRUE( Palette.Surface1 == Maths::FColor::FromHex( 0x51576dU ) );
    LUMEN_CHECK_TRUE( Palette.Surface0 == Maths::FColor::FromHex( 0x414559U ) );
    LUMEN_CHECK_TRUE( Palette.Base == Maths::FColor::FromHex( 0x303446U ) );
    LUMEN_CHECK_TRUE( Palette.Mantle == Maths::FColor::FromHex( 0x292c3cU ) );
    LUMEN_CHECK_TRUE( Palette.Crust == Maths::FColor::FromHex( 0x232634U ) );
}

LUMEN_TEST( CatppuccinPalette, MacchiatoMatchesTheSpecification )
{
    const UI::FCatppuccinPalette &Palette = UI::Catppuccin::Macchiato;
    LUMEN_CHECK_TRUE( Palette.Rosewater == Maths::FColor::FromHex( 0xf4dbd6U ) );
    LUMEN_CHECK_TRUE( Palette.Flamingo == Maths::FColor::FromHex( 0xf0c6c6U ) );
    LUMEN_CHECK_TRUE( Palette.Pink == Maths::FColor::FromHex( 0xf5bde6U ) );
    LUMEN_CHECK_TRUE( Palette.Mauve == Maths::FColor::FromHex( 0xc6a0f6U ) );
    LUMEN_CHECK_TRUE( Palette.Red == Maths::FColor::FromHex( 0xed8796U ) );
    LUMEN_CHECK_TRUE( Palette.Maroon == Maths::FColor::FromHex( 0xee99a0U ) );
    LUMEN_CHECK_TRUE( Palette.Peach == Maths::FColor::FromHex( 0xf5a97fU ) );
    LUMEN_CHECK_TRUE( Palette.Yellow == Maths::FColor::FromHex( 0xeed49fU ) );
    LUMEN_CHECK_TRUE( Palette.Green == Maths::FColor::FromHex( 0xa6da95U ) );
    LUMEN_CHECK_TRUE( Palette.Teal == Maths::FColor::FromHex( 0x8bd5caU ) );
    LUMEN_CHECK_TRUE( Palette.Sky == Maths::FColor::FromHex( 0x91d7e3U ) );
    LUMEN_CHECK_TRUE( Palette.Sapphire == Maths::FColor::FromHex( 0x7dc4e4U ) );
    LUMEN_CHECK_TRUE( Palette.Blue == Maths::FColor::FromHex( 0x8aadf4U ) );
    LUMEN_CHECK_TRUE( Palette.Lavender == Maths::FColor::FromHex( 0xb7bdf8U ) );
    LUMEN_CHECK_TRUE( Palette.Text == Maths::FColor::FromHex( 0xcad3f5U ) );
    LUMEN_CHECK_TRUE( Palette.Subtext1 == Maths::FColor::FromHex( 0xb8c0e0U ) );
    LUMEN_CHECK_TRUE( Palette.Subtext0 == Maths::FColor::FromHex( 0xa5adcbU ) );
    LUMEN_CHECK_TRUE( Palette.Overlay2 == Maths::FColor::FromHex( 0x939ab7U ) );
    LUMEN_CHECK_TRUE( Palette.Overlay1 == Maths::FColor::FromHex( 0x8087a2U ) );
    LUMEN_CHECK_TRUE( Palette.Overlay0 == Maths::FColor::FromHex( 0x6e738dU ) );
    LUMEN_CHECK_TRUE( Palette.Surface2 == Maths::FColor::FromHex( 0x5b6078U ) );
    LUMEN_CHECK_TRUE( Palette.Surface1 == Maths::FColor::FromHex( 0x494d64U ) );
    LUMEN_CHECK_TRUE( Palette.Surface0 == Maths::FColor::FromHex( 0x363a4fU ) );
    LUMEN_CHECK_TRUE( Palette.Base == Maths::FColor::FromHex( 0x24273aU ) );
    LUMEN_CHECK_TRUE( Palette.Mantle == Maths::FColor::FromHex( 0x1e2030U ) );
    LUMEN_CHECK_TRUE( Palette.Crust == Maths::FColor::FromHex( 0x181926U ) );
}

LUMEN_TEST( CatppuccinPalette, MochaMatchesTheSpecification )
{
    const UI::FCatppuccinPalette &Palette = UI::Catppuccin::Mocha;
    LUMEN_CHECK_TRUE( Palette.Rosewater == Maths::FColor::FromHex( 0xf5e0dcU ) );
    LUMEN_CHECK_TRUE( Palette.Flamingo == Maths::FColor::FromHex( 0xf2cdcdU ) );
    LUMEN_CHECK_TRUE( Palette.Pink == Maths::FColor::FromHex( 0xf5c2e7U ) );
    LUMEN_CHECK_TRUE( Palette.Mauve == Maths::FColor::FromHex( 0xcba6f7U ) );
    LUMEN_CHECK_TRUE( Palette.Red == Maths::FColor::FromHex( 0xf38ba8U ) );
    LUMEN_CHECK_TRUE( Palette.Maroon == Maths::FColor::FromHex( 0xeba0acU ) );
    LUMEN_CHECK_TRUE( Palette.Peach == Maths::FColor::FromHex( 0xfab387U ) );
    LUMEN_CHECK_TRUE( Palette.Yellow == Maths::FColor::FromHex( 0xf9e2afU ) );
    LUMEN_CHECK_TRUE( Palette.Green == Maths::FColor::FromHex( 0xa6e3a1U ) );
    LUMEN_CHECK_TRUE( Palette.Teal == Maths::FColor::FromHex( 0x94e2d5U ) );
    LUMEN_CHECK_TRUE( Palette.Sky == Maths::FColor::FromHex( 0x89dcebU ) );
    LUMEN_CHECK_TRUE( Palette.Sapphire == Maths::FColor::FromHex( 0x74c7ecU ) );
    LUMEN_CHECK_TRUE( Palette.Blue == Maths::FColor::FromHex( 0x89b4faU ) );
    LUMEN_CHECK_TRUE( Palette.Lavender == Maths::FColor::FromHex( 0xb4befeU ) );
    LUMEN_CHECK_TRUE( Palette.Text == Maths::FColor::FromHex( 0xcdd6f4U ) );
    LUMEN_CHECK_TRUE( Palette.Subtext1 == Maths::FColor::FromHex( 0xbac2deU ) );
    LUMEN_CHECK_TRUE( Palette.Subtext0 == Maths::FColor::FromHex( 0xa6adc8U ) );
    LUMEN_CHECK_TRUE( Palette.Overlay2 == Maths::FColor::FromHex( 0x9399b2U ) );
    LUMEN_CHECK_TRUE( Palette.Overlay1 == Maths::FColor::FromHex( 0x7f849cU ) );
    LUMEN_CHECK_TRUE( Palette.Overlay0 == Maths::FColor::FromHex( 0x6c7086U ) );
    LUMEN_CHECK_TRUE( Palette.Surface2 == Maths::FColor::FromHex( 0x585b70U ) );
    LUMEN_CHECK_TRUE( Palette.Surface1 == Maths::FColor::FromHex( 0x45475aU ) );
    LUMEN_CHECK_TRUE( Palette.Surface0 == Maths::FColor::FromHex( 0x313244U ) );
    LUMEN_CHECK_TRUE( Palette.Base == Maths::FColor::FromHex( 0x1e1e2eU ) );
    LUMEN_CHECK_TRUE( Palette.Mantle == Maths::FColor::FromHex( 0x181825U ) );
    LUMEN_CHECK_TRUE( Palette.Crust == Maths::FColor::FromHex( 0x11111bU ) );
}

LUMEN_TEST( CatppuccinTheme, MapsEverySemanticRoleToItsPaletteColor )
{
    CheckThemeMapping( UI::Themes::CatppuccinLatte, UI::Catppuccin::Latte );
    CheckThemeMapping( UI::Themes::CatppuccinFrappe, UI::Catppuccin::Frappe );
    CheckThemeMapping( UI::Themes::CatppuccinMacchiato, UI::Catppuccin::Macchiato );
    CheckThemeMapping( UI::Themes::CatppuccinMocha, UI::Catppuccin::Mocha );
}

} // namespace Lumen

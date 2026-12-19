/**
 * @file ColorPalette.hpp
 * @brief The official Catppuccin flavor palettes as straight RGBA colors.
 */

#pragma once

#include <Maths/Color.hpp>

namespace Lumen
{

namespace UI
{

    /**
     * @struct FCatppuccinPalette
     * @brief The 26 colors of one Catppuccin flavor, from Rosewater to Crust.
     * @details Colors are straight RGBA built from the specification's hex values. A palette is raw material for
     *          themes: UI code should take semantic roles from an FColorTheme instead of naming a color directly.
     */
    struct FCatppuccinPalette final
    {
        Maths::FColor Rosewater;
        Maths::FColor Flamingo;
        Maths::FColor Pink;
        Maths::FColor Mauve;
        Maths::FColor Red;
        Maths::FColor Maroon;
        Maths::FColor Peach;
        Maths::FColor Yellow;
        Maths::FColor Green;
        Maths::FColor Teal;
        Maths::FColor Sky;
        Maths::FColor Sapphire;
        Maths::FColor Blue;
        Maths::FColor Lavender;
        Maths::FColor Text;
        Maths::FColor Subtext1;
        Maths::FColor Subtext0;
        Maths::FColor Overlay2;
        Maths::FColor Overlay1;
        Maths::FColor Overlay0;
        Maths::FColor Surface2;
        Maths::FColor Surface1;
        Maths::FColor Surface0;
        Maths::FColor Base;
        Maths::FColor Mantle;
        Maths::FColor Crust;
    };

    namespace Catppuccin
    {

        /** @brief Catppuccin Latte (light), https://catppuccin.com/palette/. */
        inline constexpr FCatppuccinPalette Latte{
            .Rosewater = Maths::FColor::FromHex( 0xdc8a78U ),
            .Flamingo  = Maths::FColor::FromHex( 0xdd7878U ),
            .Pink      = Maths::FColor::FromHex( 0xea76cbU ),
            .Mauve     = Maths::FColor::FromHex( 0x8839efU ),
            .Red       = Maths::FColor::FromHex( 0xd20f39U ),
            .Maroon    = Maths::FColor::FromHex( 0xe64553U ),
            .Peach     = Maths::FColor::FromHex( 0xfe640bU ),
            .Yellow    = Maths::FColor::FromHex( 0xdf8e1dU ),
            .Green     = Maths::FColor::FromHex( 0x40a02bU ),
            .Teal      = Maths::FColor::FromHex( 0x179299U ),
            .Sky       = Maths::FColor::FromHex( 0x04a5e5U ),
            .Sapphire  = Maths::FColor::FromHex( 0x209fb5U ),
            .Blue      = Maths::FColor::FromHex( 0x1e66f5U ),
            .Lavender  = Maths::FColor::FromHex( 0x7287fdU ),
            .Text      = Maths::FColor::FromHex( 0x4c4f69U ),
            .Subtext1  = Maths::FColor::FromHex( 0x5c5f77U ),
            .Subtext0  = Maths::FColor::FromHex( 0x6c6f85U ),
            .Overlay2  = Maths::FColor::FromHex( 0x7c7f93U ),
            .Overlay1  = Maths::FColor::FromHex( 0x8c8fa1U ),
            .Overlay0  = Maths::FColor::FromHex( 0x9ca0b0U ),
            .Surface2  = Maths::FColor::FromHex( 0xacb0beU ),
            .Surface1  = Maths::FColor::FromHex( 0xbcc0ccU ),
            .Surface0  = Maths::FColor::FromHex( 0xccd0daU ),
            .Base      = Maths::FColor::FromHex( 0xeff1f5U ),
            .Mantle    = Maths::FColor::FromHex( 0xe6e9efU ),
            .Crust     = Maths::FColor::FromHex( 0xdce0e8U ),
        };

        /** @brief Catppuccin Frappe (dark). */
        inline constexpr FCatppuccinPalette Frappe{
            .Rosewater = Maths::FColor::FromHex( 0xf2d5cfU ),
            .Flamingo  = Maths::FColor::FromHex( 0xeebebeU ),
            .Pink      = Maths::FColor::FromHex( 0xf4b8e4U ),
            .Mauve     = Maths::FColor::FromHex( 0xca9ee6U ),
            .Red       = Maths::FColor::FromHex( 0xe78284U ),
            .Maroon    = Maths::FColor::FromHex( 0xea999cU ),
            .Peach     = Maths::FColor::FromHex( 0xef9f76U ),
            .Yellow    = Maths::FColor::FromHex( 0xe5c890U ),
            .Green     = Maths::FColor::FromHex( 0xa6d189U ),
            .Teal      = Maths::FColor::FromHex( 0x81c8beU ),
            .Sky       = Maths::FColor::FromHex( 0x99d1dbU ),
            .Sapphire  = Maths::FColor::FromHex( 0x85c1dcU ),
            .Blue      = Maths::FColor::FromHex( 0x8caaeeU ),
            .Lavender  = Maths::FColor::FromHex( 0xbabbf1U ),
            .Text      = Maths::FColor::FromHex( 0xc6d0f5U ),
            .Subtext1  = Maths::FColor::FromHex( 0xb5bfe2U ),
            .Subtext0  = Maths::FColor::FromHex( 0xa5adceU ),
            .Overlay2  = Maths::FColor::FromHex( 0x949cbbU ),
            .Overlay1  = Maths::FColor::FromHex( 0x838ba7U ),
            .Overlay0  = Maths::FColor::FromHex( 0x737994U ),
            .Surface2  = Maths::FColor::FromHex( 0x626880U ),
            .Surface1  = Maths::FColor::FromHex( 0x51576dU ),
            .Surface0  = Maths::FColor::FromHex( 0x414559U ),
            .Base      = Maths::FColor::FromHex( 0x303446U ),
            .Mantle    = Maths::FColor::FromHex( 0x292c3cU ),
            .Crust     = Maths::FColor::FromHex( 0x232634U ),
        };

        /** @brief Catppuccin Macchiato (dark). */
        inline constexpr FCatppuccinPalette Macchiato{
            .Rosewater = Maths::FColor::FromHex( 0xf4dbd6U ),
            .Flamingo  = Maths::FColor::FromHex( 0xf0c6c6U ),
            .Pink      = Maths::FColor::FromHex( 0xf5bde6U ),
            .Mauve     = Maths::FColor::FromHex( 0xc6a0f6U ),
            .Red       = Maths::FColor::FromHex( 0xed8796U ),
            .Maroon    = Maths::FColor::FromHex( 0xee99a0U ),
            .Peach     = Maths::FColor::FromHex( 0xf5a97fU ),
            .Yellow    = Maths::FColor::FromHex( 0xeed49fU ),
            .Green     = Maths::FColor::FromHex( 0xa6da95U ),
            .Teal      = Maths::FColor::FromHex( 0x8bd5caU ),
            .Sky       = Maths::FColor::FromHex( 0x91d7e3U ),
            .Sapphire  = Maths::FColor::FromHex( 0x7dc4e4U ),
            .Blue      = Maths::FColor::FromHex( 0x8aadf4U ),
            .Lavender  = Maths::FColor::FromHex( 0xb7bdf8U ),
            .Text      = Maths::FColor::FromHex( 0xcad3f5U ),
            .Subtext1  = Maths::FColor::FromHex( 0xb8c0e0U ),
            .Subtext0  = Maths::FColor::FromHex( 0xa5adcbU ),
            .Overlay2  = Maths::FColor::FromHex( 0x939ab7U ),
            .Overlay1  = Maths::FColor::FromHex( 0x8087a2U ),
            .Overlay0  = Maths::FColor::FromHex( 0x6e738dU ),
            .Surface2  = Maths::FColor::FromHex( 0x5b6078U ),
            .Surface1  = Maths::FColor::FromHex( 0x494d64U ),
            .Surface0  = Maths::FColor::FromHex( 0x363a4fU ),
            .Base      = Maths::FColor::FromHex( 0x24273aU ),
            .Mantle    = Maths::FColor::FromHex( 0x1e2030U ),
            .Crust     = Maths::FColor::FromHex( 0x181926U ),
        };

        /** @brief Catppuccin Mocha (dark, the console's default). */
        inline constexpr FCatppuccinPalette Mocha{
            .Rosewater = Maths::FColor::FromHex( 0xf5e0dcU ),
            .Flamingo  = Maths::FColor::FromHex( 0xf2cdcdU ),
            .Pink      = Maths::FColor::FromHex( 0xf5c2e7U ),
            .Mauve     = Maths::FColor::FromHex( 0xcba6f7U ),
            .Red       = Maths::FColor::FromHex( 0xf38ba8U ),
            .Maroon    = Maths::FColor::FromHex( 0xeba0acU ),
            .Peach     = Maths::FColor::FromHex( 0xfab387U ),
            .Yellow    = Maths::FColor::FromHex( 0xf9e2afU ),
            .Green     = Maths::FColor::FromHex( 0xa6e3a1U ),
            .Teal      = Maths::FColor::FromHex( 0x94e2d5U ),
            .Sky       = Maths::FColor::FromHex( 0x89dcebU ),
            .Sapphire  = Maths::FColor::FromHex( 0x74c7ecU ),
            .Blue      = Maths::FColor::FromHex( 0x89b4faU ),
            .Lavender  = Maths::FColor::FromHex( 0xb4befeU ),
            .Text      = Maths::FColor::FromHex( 0xcdd6f4U ),
            .Subtext1  = Maths::FColor::FromHex( 0xbac2deU ),
            .Subtext0  = Maths::FColor::FromHex( 0xa6adc8U ),
            .Overlay2  = Maths::FColor::FromHex( 0x9399b2U ),
            .Overlay1  = Maths::FColor::FromHex( 0x7f849cU ),
            .Overlay0  = Maths::FColor::FromHex( 0x6c7086U ),
            .Surface2  = Maths::FColor::FromHex( 0x585b70U ),
            .Surface1  = Maths::FColor::FromHex( 0x45475aU ),
            .Surface0  = Maths::FColor::FromHex( 0x313244U ),
            .Base      = Maths::FColor::FromHex( 0x1e1e2eU ),
            .Mantle    = Maths::FColor::FromHex( 0x181825U ),
            .Crust     = Maths::FColor::FromHex( 0x11111bU ),
        };

    } // namespace Catppuccin

} // namespace UI

} // namespace Lumen

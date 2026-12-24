/**
 * @file ViewTestFont.hpp
 * @brief The packaged overlay font, baked for the tests that draw a view without the overlay provider.
 */

#pragma once

#include <Tests/UnitTest.hpp>

#include <UI/FontAtlas.hpp>
#include <UI/OverlayFont.hpp>

namespace Lumen
{

namespace DevConsole
{

    /** @brief A 16 unit font at InContentScale, under a generation of the caller's choice. */
    [[nodiscard]] inline UI::FOverlayFont MakeTestFont ( const Float32 InContentScale = 1.0F, const UInt64 InGeneration = 0ULL )
    {
        const auto PixelHeight = UI::ResolveOverlayFontPixelHeight( 16U, InContentScale );
        LUMEN_CHECK_HAS_VALUE( PixelHeight );
        auto Baked = UI::FFontAtlas::Bake( { .FontPath = "Lumen/Fonts/JetBrainsMono-Regular.ttf", .PixelHeight = *PixelHeight } );
        LUMEN_CHECK_HAS_VALUE( Baked );
        return UI::MakeOverlayFont( MakeShared<const UI::FFontAtlas>( std::move( *Baked ) ), InContentScale, InGeneration );
    }

} // namespace DevConsole

} // namespace Lumen

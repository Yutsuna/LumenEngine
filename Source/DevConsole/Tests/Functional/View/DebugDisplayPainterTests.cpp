/**
 * @file DebugDisplayPainterTests.cpp
 * @brief Where the debug display draws, and in which colors.
 */

#include "ViewTestFont.hpp"

#include <Maths/Scalar.hpp>

#include <Tests/UnitTest.hpp>

#include <UI/ColorTheme.hpp>

#include <View/DebugDisplayPainter.hpp>

namespace Lumen
{

namespace
{

    using ESeverity = DevConsole::EDebugDisplaySeverity;

    inline constexpr FRenderExtent3D Extent{ .Width = 800U, .Height = 600U, .Depth = 1U };

    /** @brief The box around InVertices. */
    struct FBounds final
    {
        Maths::FVec2f Min;
        Maths::FVec2f Max;
    };

    [[nodiscard]] FBounds MeasureBounds ( const TSpan<const UI::FOverlayVertex> InVertices )
    {
        LUMEN_CHECK_FALSE( InVertices.empty() );
        FBounds Bounds{ .Min = InVertices.front().Position, .Max = InVertices.front().Position };
        for ( const UI::FOverlayVertex &Vertex : InVertices )
        {
            Bounds.Min = { Maths::Min( Bounds.Min.X, Vertex.Position.X ), Maths::Min( Bounds.Min.Y, Vertex.Position.Y ) };
            Bounds.Max = { Maths::Max( Bounds.Max.X, Vertex.Position.X ), Maths::Max( Bounds.Max.Y, Vertex.Position.Y ) };
        }
        return Bounds;
    }

    /** @brief The box behind the text: the first quad. */
    [[nodiscard]] FBounds MeasureBox ( const UI::FRenderOverlayFrame &InFrame )
    {
        return MeasureBounds( TSpan<const UI::FOverlayVertex>( InFrame.Vertices ).first( 4ULL ) );
    }

} // namespace

LUMEN_TEST( DebugDisplayPainter, KeepsItsRightEdgeWhateverItsText )
{
    DevConsole::FDebugDisplayPainter Painter( DevConsole::MakeTestFont() );

    const TVector<DevConsole::FDebugDisplayLine> Short{ { .Text = "FPS 9" } };
    const FBounds ShortBox = MeasureBox( Painter.Paint( Short, Extent, UI::Themes::CatppuccinMocha ) );
    LUMEN_CHECK_TRUE( ShortBox.Max.X < 800.0F );
    LUMEN_CHECK_TRUE( ShortBox.Max.X > 780.0F );
    LUMEN_CHECK_TRUE( ShortBox.Min.Y > 0.0F );

    const TVector<DevConsole::FDebugDisplayLine> Long{ { .Text = "FPS 143.8 | 6.95 ms" }, { .Text = "Tick" } };
    const FBounds LongBox = MeasureBox( Painter.Paint( Long, Extent, UI::Themes::CatppuccinMocha ) );
    LUMEN_CHECK_EQ( LongBox.Max.X, ShortBox.Max.X );
    LUMEN_CHECK_EQ( LongBox.Min.Y, ShortBox.Min.Y );
    LUMEN_CHECK_TRUE( LongBox.Min.X < ShortBox.Min.X );
    LUMEN_CHECK_TRUE( LongBox.Max.Y > ShortBox.Max.Y );
}

LUMEN_TEST( DebugDisplayPainter, HoldsEveryLineInsideItsBox )
{
    DevConsole::FDebugDisplayPainter Painter( DevConsole::MakeTestFont( 1.5F, 7ULL ) );
    LUMEN_CHECK_EQ( Painter.GetFontGeneration(), 7ULL );

    const TVector<DevConsole::FDebugDisplayLine> Lines{ { .Text = "Worlds 1 | Actors 87" }, { .Text = "gjpqy|" } };
    const UI::FRenderOverlayFrame &Frame = Painter.Paint( Lines, Extent, UI::Themes::CatppuccinMocha );
    const FBounds Box                    = MeasureBox( Frame );
    const FBounds Everything             = MeasureBounds( Frame.Vertices );
    LUMEN_CHECK_TRUE( Everything.Min.X == Box.Min.X and Everything.Min.Y == Box.Min.Y );
    LUMEN_CHECK_TRUE( Everything.Max.X == Box.Max.X and Everything.Max.Y == Box.Max.Y );
    LUMEN_CHECK_TRUE( Box.Max.X > 1.5F * 780.0F );
}

LUMEN_TEST( DebugDisplayPainter, ColorsALineByItsSeverity )
{
    DevConsole::FDebugDisplayPainter Painter( DevConsole::MakeTestFont() );
    const UI::FColorTheme &Theme = UI::Themes::CatppuccinLatte;

    const auto GetTextColor = [&] ( const ESeverity InSeverity )
    {
        const TVector<DevConsole::FDebugDisplayLine> Lines{ { .Text = "RAM", .Severity = InSeverity } };
        return Painter.Paint( Lines, Extent, Theme ).Vertices.back().Color;
    };
    LUMEN_CHECK_TRUE( GetTextColor( ESeverity::Normal ) == Theme.Text );
    LUMEN_CHECK_TRUE( GetTextColor( ESeverity::Warning ) == Theme.Warning );
    LUMEN_CHECK_TRUE( GetTextColor( ESeverity::Critical ) == Theme.Error );
}

LUMEN_TEST( DebugDisplayPainter, DrawsNothingWithoutLines )
{
    DevConsole::FDebugDisplayPainter Painter( DevConsole::MakeTestFont() );
    LUMEN_CHECK_TRUE( Painter.Paint( {}, Extent, UI::Themes::CatppuccinMocha ).IsEmpty() );
}

} // namespace Lumen

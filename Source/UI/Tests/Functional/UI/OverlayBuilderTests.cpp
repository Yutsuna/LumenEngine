/**
 * @file OverlayBuilderTests.cpp
 * @brief Geometry recorded for rectangles, text and scissors.
 */

#include <Tests/UnitTest.hpp>

#include <UI/FontAtlas.hpp>
#include <UI/OverlayBuilder.hpp>

#include <type_traits>

namespace Lumen
{

namespace
{

    static_assert( std::is_same_v<decltype( UI::FOverlayVertex::Color ), Maths::FColor> );

    const UI::FFontAtlas &GetAtlas ()
    {
        static const UI::FFontAtlas Atlas = []
        {
            auto Baked = UI::FFontAtlas::Bake( { .FontPath = "Lumen/Fonts/JetBrainsMono-Regular.ttf", .PixelHeight = 16U } );
            LUMEN_CHECK_MSG( Baked.HasValue(), Baked ? "" : Baked.Error().Message.c_str() );
            return std::move( *Baked );
        }();
        return Atlas;
    }

    const UI::FOverlayFont &GetFont ()
    {
        static const UI::FOverlayFont Font = UI::MakeOverlayFont( MakeShared<const UI::FFontAtlas>( GetAtlas() ), 1.0F, 0ULL );
        return Font;
    }

    constexpr Maths::FColor Red{ 1.0F, 0.0F, 0.0F, 1.0F };

    void CheckIndicesAreValid ( const UI::FRenderOverlayFrame &InFrame )
    {
        UInt32 Covered = 0U;
        for ( const UI::FOverlayDraw &Draw : InFrame.Draws )
        {
            LUMEN_CHECK_EQ( Draw.FirstIndex, Covered );
            Covered += Draw.IndexCount;
        }
        LUMEN_CHECK_EQ( static_cast<USize>( Covered ), InFrame.Indices.size() );
        for ( const UInt32 Index : InFrame.Indices )
        {
            LUMEN_CHECK_TRUE( Index < InFrame.Vertices.size() );
        }
    }

} // namespace

LUMEN_TEST( OverlayBuilder, ARectangleIsOneSolidQuadWithPremultipliedColor )
{
    UI::FOverlayBuilder Builder( GetFont() );
    Builder.AddRect( { 10.0F, 20.0F }, { 30.0F, 40.0F }, { 1.0F, 0.5F, 0.0F, 0.5F } );

    const UI::FRenderOverlayFrame &Frame = Builder.GetFrame();
    LUMEN_CHECK_EQ( Frame.Vertices.size(), 4ULL );
    LUMEN_CHECK_EQ( Frame.Indices.size(), 6ULL );
    LUMEN_CHECK_EQ( Frame.Draws.size(), 1ULL );
    LUMEN_CHECK_FALSE( Frame.Draws[0].bScissored );

    LUMEN_CHECK_TRUE( Frame.Vertices[0].Position == Maths::FVec2f( 10.0F, 20.0F ) );
    LUMEN_CHECK_TRUE( Frame.Vertices[3].Position == Maths::FVec2f( 40.0F, 60.0F ) );
    for ( const UI::FOverlayVertex &Vertex : Frame.Vertices )
    {
        LUMEN_CHECK_TRUE( Vertex.UV == GetAtlas().GetSolidUV() );
        LUMEN_CHECK_TRUE( Vertex.Color == Maths::FColor( 0.5F, 0.25F, 0.0F, 0.5F ) );
    }
    CheckIndicesAreValid( Frame );
}

LUMEN_TEST( OverlayBuilder, EmptyAndInvisibleRectanglesAddNothing )
{
    UI::FOverlayBuilder Builder( GetFont() );
    Builder.AddRect( { 0.0F, 0.0F }, { 0.0F, 10.0F }, Red );
    Builder.AddRect( { 0.0F, 0.0F }, { 10.0F, -1.0F }, Red );
    Builder.AddRect( { 0.0F, 0.0F }, { 10.0F, 10.0F }, { 1.0F, 1.0F, 1.0F, 0.0F } );

    LUMEN_CHECK_TRUE( Builder.GetFrame().IsEmpty() );
    LUMEN_CHECK_TRUE( Builder.GetFrame().Vertices.empty() );
}

LUMEN_TEST( OverlayBuilder, ShapesUnderTheSameScissorShareOneDraw )
{
    UI::FOverlayBuilder Builder( GetFont() );
    Builder.AddRect( { 0.0F, 0.0F }, { 4.0F, 4.0F }, Red );
    Builder.AddRect( { 8.0F, 0.0F }, { 4.0F, 4.0F }, Red );

    LUMEN_CHECK_EQ( Builder.GetFrame().Draws.size(), 1ULL );
    LUMEN_CHECK_EQ( Builder.GetFrame().Draws[0].IndexCount, 12U );
}

LUMEN_TEST( OverlayBuilder, ScissorChangesSplitTheDrawsAndNestedOnesIntersect )
{
    UI::FOverlayBuilder Builder( GetFont() );
    Builder.AddRect( { 0.0F, 0.0F }, { 4.0F, 4.0F }, Red );
    Builder.PushScissor( { .X = 10, .Y = 10, .Width = 100U, .Height = 100U } );
    Builder.AddRect( { 12.0F, 12.0F }, { 4.0F, 4.0F }, Red );
    Builder.PushScissor( { .X = 50, .Y = 0, .Width = 100U, .Height = 60U } );
    Builder.AddRect( { 52.0F, 12.0F }, { 4.0F, 4.0F }, Red );
    Builder.PopScissor();
    Builder.AddRect( { 20.0F, 20.0F }, { 4.0F, 4.0F }, Red );
    Builder.PopScissor();
    Builder.AddRect( { 30.0F, 30.0F }, { 4.0F, 4.0F }, Red );
    Builder.PopScissor(); /** NOTE: Extra pop is harmless. */

    const UI::FRenderOverlayFrame &Frame = Builder.GetFrame();
    LUMEN_CHECK_EQ( Frame.Draws.size(), 5ULL );
    LUMEN_CHECK_FALSE( Frame.Draws[0].bScissored );

    LUMEN_CHECK_TRUE( Frame.Draws[1].bScissored );
    LUMEN_CHECK_EQ( Frame.Draws[1].Scissor.X, 10 );
    LUMEN_CHECK_EQ( Frame.Draws[1].Scissor.Width, 100U );

    /**
     * INFO: x 10..110 intersected with 50..150 is 50..110; y 10..110 with 0..60 is 10..60.
     */
    LUMEN_CHECK_EQ( Frame.Draws[2].Scissor.X, 50 );
    LUMEN_CHECK_EQ( Frame.Draws[2].Scissor.Width, 60U );
    LUMEN_CHECK_EQ( Frame.Draws[2].Scissor.Y, 10 );
    LUMEN_CHECK_EQ( Frame.Draws[2].Scissor.Height, 50U );

    LUMEN_CHECK_EQ( Frame.Draws[3].Scissor.Width, 100U );
    LUMEN_CHECK_FALSE( Frame.Draws[4].bScissored );
    CheckIndicesAreValid( Frame );
}

LUMEN_TEST( OverlayBuilder, DisjointScissorsIntersectToNothing )
{
    UI::FOverlayBuilder Builder( GetFont() );
    Builder.PushScissor( { .X = 0, .Y = 0, .Width = 10U, .Height = 10U } );
    Builder.PushScissor( { .X = 50, .Y = 50, .Width = 10U, .Height = 10U } );
    Builder.AddRect( { 0.0F, 0.0F }, { 100.0F, 100.0F }, Red );

    LUMEN_CHECK_EQ( Builder.GetFrame().Draws.size(), 1ULL );
    LUMEN_CHECK_EQ( Builder.GetFrame().Draws[0].Scissor.Width, 0U );
    LUMEN_CHECK_EQ( Builder.GetFrame().Draws[0].Scissor.Height, 0U );
}

LUMEN_TEST( OverlayBuilder, TextAdvancesOneCellPerCharacterAndSkipsBlanks )
{
    UI::FOverlayBuilder Builder( GetFont() );
    const Float32 Advance = GetAtlas().GetAdvance();

    const Float32 End = Builder.AddText( { 5.0F, 7.0F }, "Ab c", Red );

    /**
     * INFO: Three visible glyphs, one blank; the pen moved four cells.
     */
    LUMEN_CHECK_EQ( Builder.GetFrame().Vertices.size(), 12ULL );
    LUMEN_CHECK_EQ( Builder.GetFrame().Draws.size(), 1ULL );
    LUMEN_CHECK_TRUE( End == 5.0F + 4.0F * Advance );
    CheckIndicesAreValid( Builder.GetFrame() );

    /**
     * INFO: Glyph quads sit on whole pixels so the coverage is not resampled.
     */
    for ( const UI::FOverlayVertex &Vertex : Builder.GetFrame().Vertices )
    {
        LUMEN_CHECK_TRUE( Vertex.Position.X == static_cast<Float32>( static_cast<Int32>( Vertex.Position.X ) ) );
        LUMEN_CHECK_TRUE( Vertex.Position.Y == static_cast<Float32>( static_cast<Int32>( Vertex.Position.Y ) ) );
    }
}

LUMEN_TEST( OverlayBuilder, NewlinesAndTabsMoveThePen )
{
    UI::FOverlayBuilder Builder( GetFont() );
    const Float32 Advance    = GetAtlas().GetAdvance();
    const Float32 LineHeight = GetAtlas().GetLineHeight();

    const Float32 End = Builder.AddText( { 0.0F, 0.0F }, "ab\nc\td", Red );
    LUMEN_CHECK_EQ( Builder.GetFrame().Vertices.size(), 16ULL );

    /**
     * INFO: 'c' at column 0, the tab jumps to column 4, 'd' occupies column 4, the pen ends at column 5.
     */
    LUMEN_CHECK_TRUE( End == 5.0F * Advance );

    const Float32 FirstLineTop  = Builder.GetFrame().Vertices[0].Position.Y;
    const Float32 SecondLineTop = Builder.GetFrame().Vertices[8].Position.Y;
    LUMEN_CHECK_TRUE( SecondLineTop - FirstLineTop >= LineHeight - 4.0F );
    LUMEN_CHECK_TRUE( SecondLineTop - FirstLineTop <= LineHeight + 4.0F );
}

LUMEN_TEST( OverlayBuilder, Utf8TextAndMalformedBytesBothDrawGlyphs )
{
    UI::FOverlayBuilder Builder( GetFont() );
    const Float32 Advance = GetAtlas().GetAdvance();

    /**
     * INFO: "é" is the two bytes C3 A9 and one cell; the stray 0xFF byte is one fallback cell.
     */
    const Float32 End = Builder.AddText( { 0.0F, 0.0F }, "\xC3\xA9\xFF", Red );
    LUMEN_CHECK_EQ( Builder.GetFrame().Vertices.size(), 8ULL );
    LUMEN_CHECK_TRUE( End == 2.0F * Advance );

    const UI::FGlyph &Accented = GetAtlas().FindGlyph( 0xE9U );
    LUMEN_CHECK_TRUE( Builder.GetFrame().Vertices[0].UV == Accented.UVMin );
    const UI::FGlyph &Fallback = GetAtlas().FindGlyph( 0xFFFDU );
    LUMEN_CHECK_TRUE( Builder.GetFrame().Vertices[4].UV == Fallback.UVMin );
}

LUMEN_TEST( OverlayBuilder, TransparentTextDrawsNothingButStillAdvances )
{
    UI::FOverlayBuilder Builder( GetFont() );
    const Float32 End = Builder.AddText( { 0.0F, 0.0F }, "abc", { 1.0F, 1.0F, 1.0F, 0.0F } );

    LUMEN_CHECK_TRUE( Builder.GetFrame().IsEmpty() );
    LUMEN_CHECK_TRUE( End == 3.0F * GetAtlas().GetAdvance() );
}

LUMEN_TEST( OverlayBuilder, AVerticalGradientIsOneQuadWithPremultipliedEndpoints )
{
    UI::FOverlayBuilder Builder( GetFont() );
    Builder.AddVerticalGradient( { 10.0F, 20.0F }, { 30.0F, 40.0F }, { 1.0F, 0.5F, 0.0F, 0.5F }, { 0.0F, 0.25F, 1.0F, 1.0F } );

    const UI::FRenderOverlayFrame &Frame = Builder.GetFrame();
    LUMEN_CHECK_EQ( Frame.Vertices.size(), 4ULL );
    LUMEN_CHECK_EQ( Frame.Indices.size(), 6ULL );
    LUMEN_CHECK_EQ( Frame.Draws.size(), 1ULL );

    LUMEN_CHECK_TRUE( Frame.Vertices[0].Position == Maths::FVec2f( 10.0F, 20.0F ) );
    LUMEN_CHECK_TRUE( Frame.Vertices[1].Position == Maths::FVec2f( 40.0F, 20.0F ) );
    LUMEN_CHECK_TRUE( Frame.Vertices[2].Position == Maths::FVec2f( 10.0F, 60.0F ) );
    LUMEN_CHECK_TRUE( Frame.Vertices[3].Position == Maths::FVec2f( 40.0F, 60.0F ) );
    for ( const UI::FOverlayVertex &Vertex : Frame.Vertices )
    {
        LUMEN_CHECK_TRUE( Vertex.UV == GetAtlas().GetSolidUV() );
    }

    const Maths::FColor Top{ 0.5F, 0.25F, 0.0F, 0.5F };
    const Maths::FColor Bottom{ 0.0F, 0.25F, 1.0F, 1.0F };
    LUMEN_CHECK_TRUE( Frame.Vertices[0].Color == Top );
    LUMEN_CHECK_TRUE( Frame.Vertices[1].Color == Top );
    LUMEN_CHECK_TRUE( Frame.Vertices[2].Color == Bottom );
    LUMEN_CHECK_TRUE( Frame.Vertices[3].Color == Bottom );
    CheckIndicesAreValid( Frame );
}

LUMEN_TEST( OverlayBuilder, AHorizontalGradientVariesLeftToRight )
{
    UI::FOverlayBuilder Builder( GetFont() );
    Builder.AddHorizontalGradient( { 2.0F, 4.0F }, { 20.0F, 8.0F }, { 0.0F, 0.0F, 1.0F, 0.5F }, { 1.0F, 0.5F, 0.0F, 1.0F } );

    const UI::FRenderOverlayFrame &Frame = Builder.GetFrame();
    LUMEN_CHECK_EQ( Frame.Vertices.size(), 4ULL );
    LUMEN_CHECK_EQ( Frame.Draws.size(), 1ULL );

    const Maths::FColor Left{ 0.0F, 0.0F, 0.5F, 0.5F };
    const Maths::FColor Right{ 1.0F, 0.5F, 0.0F, 1.0F };
    LUMEN_CHECK_TRUE( Frame.Vertices[0].Color == Left );
    LUMEN_CHECK_TRUE( Frame.Vertices[1].Color == Right );
    LUMEN_CHECK_TRUE( Frame.Vertices[2].Color == Left );
    LUMEN_CHECK_TRUE( Frame.Vertices[3].Color == Right );
    CheckIndicesAreValid( Frame );
}

LUMEN_TEST( OverlayBuilder, EmptyOrFullyTransparentGradientsAddNothing )
{
    UI::FOverlayBuilder Builder( GetFont() );
    Builder.AddVerticalGradient( { 0.0F, 0.0F }, { 0.0F, 10.0F }, Red, Red );
    Builder.AddVerticalGradient( { 0.0F, 0.0F }, { 10.0F, -1.0F }, Red, Red );
    Builder.AddVerticalGradient( { 0.0F, 0.0F }, { 10.0F, 10.0F }, { 1.0F, 1.0F, 1.0F, 0.0F }, { 1.0F, 1.0F, 1.0F, 0.0F } );
    Builder.AddHorizontalGradient( { 0.0F, 0.0F }, { 10.0F, 10.0F }, { 1.0F, 1.0F, 1.0F, 0.0F }, { 1.0F, 1.0F, 1.0F, 0.0F } );

    LUMEN_CHECK_TRUE( Builder.GetFrame().IsEmpty() );

    /** NOTE: One transparent endpoint still draws the quad: the other side fades in. */
    Builder.AddVerticalGradient( { 0.0F, 0.0F }, { 10.0F, 10.0F }, { 1.0F, 1.0F, 1.0F, 0.0F }, { 1.0F, 1.0F, 1.0F, 1.0F } );
    LUMEN_CHECK_EQ( Builder.GetFrame().Vertices.size(), 4ULL );
    LUMEN_CHECK_TRUE( Builder.GetFrame().Vertices[0].Color == Maths::FColor( 0.0F, 0.0F, 0.0F, 0.0F ) );
    LUMEN_CHECK_TRUE( Builder.GetFrame().Vertices[2].Color == Maths::FColor( 1.0F, 1.0F, 1.0F, 1.0F ) );
}

LUMEN_TEST( OverlayBuilder, MeasuresTheLongestLine )
{
    const UI::FOverlayBuilder Builder( GetFont() );
    const Float32 Advance = GetAtlas().GetAdvance();

    LUMEN_CHECK_TRUE( Builder.MeasureText( "" ) == 0.0F );
    LUMEN_CHECK_TRUE( Builder.MeasureText( "abc" ) == 3.0F * Advance );
    LUMEN_CHECK_TRUE( Builder.MeasureText( "ab\nabcde\nabc" ) == 5.0F * Advance );
    LUMEN_CHECK_TRUE( Builder.MeasureText( "a\tb" ) == 5.0F * Advance );
}

LUMEN_TEST( OverlayBuilder, ResetKeepsTheCapacityAndStopsAllocating )
{
    UI::FOverlayBuilder Builder( GetFont() );
    const auto Build = [&Builder]
    {
        Builder.Reset();
        Builder.PushScissor( { .X = 0, .Y = 0, .Width = 200U, .Height = 100U } );
        Builder.AddRect( { 0.0F, 0.0F }, { 200.0F, 20.0F }, Red );
        Builder.AddText( { 4.0F, 2.0F }, "The quick brown fox jumps over the lazy dog", { 1.0F, 1.0F, 1.0F, 1.0F } );
        Builder.PopScissor();
    };

    Build();
    const UI::FRenderOverlayFrame &Frame     = Builder.GetFrame();
    const UI::FOverlayVertex *const Vertices = Frame.Vertices.data();
    const UInt32 *const Indices              = Frame.Indices.data();
    const USize VertexCapacity               = Frame.Vertices.capacity();
    const USize IndexCapacity                = Frame.Indices.capacity();
    const USize VertexCount                  = Frame.Vertices.size();

    for ( UInt32 Repeat = 0U; Repeat < 8U; ++Repeat )
    {
        Build();
    }
    LUMEN_CHECK_EQ( Frame.Vertices.size(), VertexCount );
    LUMEN_CHECK_TRUE( Frame.Vertices.data() == Vertices );
    LUMEN_CHECK_TRUE( Frame.Indices.data() == Indices );
    LUMEN_CHECK_EQ( Frame.Vertices.capacity(), VertexCapacity );
    LUMEN_CHECK_EQ( Frame.Indices.capacity(), IndexCapacity );

    Builder.Reset();
    LUMEN_CHECK_TRUE( Builder.GetFrame().IsEmpty() );
}

LUMEN_TEST( OverlayBuilder, ContentScaleMapsLogicalLayoutToPhysicalPixels )
{
    const UI::FOverlayFont Font = UI::MakeOverlayFont( MakeShared<const UI::FFontAtlas>( GetAtlas() ), 2.0F, 7ULL );
    UI::FOverlayBuilder Builder( Font );
    LUMEN_CHECK_EQ( Builder.GetAdvance(), GetAtlas().GetAdvance() / 2.0F );
    LUMEN_CHECK_EQ( Builder.GetLineHeight(), GetAtlas().GetLineHeight() / 2.0F );
    LUMEN_CHECK_EQ( Builder.GetFontGeneration(), 7ULL );

    Builder.AddRect( { 3.0F, 5.0F }, { 4.0F, 6.0F }, Red );
    LUMEN_CHECK_TRUE( Builder.GetFrame().Vertices[0].Position == Maths::FVec2f( 6.0F, 10.0F ) );
    LUMEN_CHECK_TRUE( Builder.GetFrame().Vertices[3].Position == Maths::FVec2f( 14.0F, 22.0F ) );

    Builder.PushScissor( { .X = 2, .Y = 3, .Width = 5U, .Height = 7U } );
    Builder.AddText( { 2.0F, 3.0F }, "M", Red );
    const UI::FOverlayDraw &TextDraw = Builder.GetFrame().Draws.back();
    LUMEN_CHECK_EQ( TextDraw.Scissor.X, 4 );
    LUMEN_CHECK_EQ( TextDraw.Scissor.Y, 6 );
    LUMEN_CHECK_EQ( TextDraw.Scissor.Width, 10U );
    LUMEN_CHECK_EQ( TextDraw.Scissor.Height, 14U );
    for ( const UI::FOverlayVertex &Vertex : Builder.GetFrame().Vertices )
    {
        LUMEN_CHECK_EQ( Vertex.Position.X, Maths::Floor( Vertex.Position.X ) );
        LUMEN_CHECK_EQ( Vertex.Position.Y, Maths::Floor( Vertex.Position.Y ) );
    }
}

} // namespace Lumen

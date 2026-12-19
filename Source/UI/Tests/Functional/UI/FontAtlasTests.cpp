/**
 * @file FontAtlasTests.cpp
 * @brief Baking of the packaged monospace font and the failure paths of the bake.
 */

#include <Algo/Equal.hpp>

#include <Templates/Array.hpp>

#include <Tests/UnitTest.hpp>

#include <Maths/Scalar.hpp>

#include <UI/FontAtlas.hpp>
#include <UI/OverlayFont.hpp>

namespace Lumen
{

namespace
{

    constexpr FStringView PackagedFont = "Lumen/Fonts/JetBrainsMono-Regular.ttf";

    UI::FFontAtlas BakePackaged ( const UInt32 InPixelHeight = 16U )
    {
        auto Atlas = UI::FFontAtlas::Bake( { .FontPath = FString( PackagedFont ), .PixelHeight = InPixelHeight } );
        LUMEN_CHECK_MSG( Atlas.HasValue(), Atlas ? "" : Atlas.Error().Message.c_str() );
        return std::move( *Atlas );
    }

    /** @return The coverage the glyph's bitmap holds, summed over its rectangle of the atlas. */
    UInt64 SumCoverage ( const UI::FFontAtlas &InAtlas, const UI::FGlyph &InGlyph )
    {
        const UInt32 X0 = static_cast<UInt32>( InGlyph.UVMin.X * static_cast<Float32>( InAtlas.GetWidth() ) + 0.5F );
        const UInt32 Y0 = static_cast<UInt32>( InGlyph.UVMin.Y * static_cast<Float32>( InAtlas.GetHeight() ) + 0.5F );
        UInt64 Sum      = 0ULL;
        for ( UInt32 Row = 0U; Row < static_cast<UInt32>( InGlyph.Size.Y ); ++Row )
        {
            for ( UInt32 Column = 0U; Column < static_cast<UInt32>( InGlyph.Size.X ); ++Column )
            {
                Sum +=
                    static_cast<UInt64>( InAtlas.GetTexels()[static_cast<USize>( Y0 + Row ) * InAtlas.GetWidth() + X0 + Column] );
            }
        }
        return Sum;
    }

} // namespace

LUMEN_TEST( FontAtlas, BakesTheLatinRangesOfThePackagedFont )
{
    const UI::FFontAtlas Atlas = BakePackaged();

    LUMEN_CHECK_TRUE( Atlas.GetWidth() > 0U and Atlas.GetHeight() > 0U );
    LUMEN_CHECK_EQ( Atlas.GetTexels().size(), static_cast<USize>( Atlas.GetWidth() ) * Atlas.GetHeight() );
    LUMEN_CHECK_TRUE( Atlas.GetAdvance() >= 6.0F and Atlas.GetAdvance() <= 16.0F );
    LUMEN_CHECK_TRUE( Atlas.GetLineHeight() >= 12.0F );

    LUMEN_CHECK_TRUE( Atlas.HasGlyph( 'A' ) );
    LUMEN_CHECK_TRUE( Atlas.HasGlyph( 0xE9U ) );  /** NOTE: é, Latin-1 Supplement. */
    LUMEN_CHECK_TRUE( Atlas.HasGlyph( 0x100U ) ); /** NOTE: Ā, Latin Extended-A. */
    LUMEN_CHECK_TRUE( Atlas.HasGlyph( ' ' ) );
    LUMEN_CHECK_FALSE( Atlas.HasGlyph( 0x08U ) );   /** NOTE: control. */
    LUMEN_CHECK_FALSE( Atlas.HasGlyph( 0x85U ) );   /** NOTE: C1 control. */
    LUMEN_CHECK_FALSE( Atlas.HasGlyph( 0x4E2DU ) ); /** NOTE: outside the baked ranges. */
    LUMEN_CHECK_TRUE( Atlas.GetGlyphCount() > 300ULL );
}

LUMEN_TEST( FontAtlas, GlyphsCarryCoverageAndTheSpaceIsBlank )
{
    const UI::FFontAtlas Atlas = BakePackaged();

    const UI::FGlyph &Letter = Atlas.FindGlyph( 'A' );
    LUMEN_CHECK_TRUE( Letter.bBaked );
    LUMEN_CHECK_TRUE( Letter.Size.X > 0.0F and Letter.Size.Y > 0.0F );
    LUMEN_CHECK_TRUE( Letter.UVMax.X > Letter.UVMin.X and Letter.UVMax.Y > Letter.UVMin.Y );
    LUMEN_CHECK_TRUE( SumCoverage( Atlas, Letter ) > 0ULL );

    const UI::FGlyph &Space = Atlas.FindGlyph( ' ' );
    LUMEN_CHECK_TRUE( Space.bBaked );
    LUMEN_CHECK_TRUE( Space.Size.X == 0.0F or Space.Size.Y == 0.0F );
}

LUMEN_TEST( FontAtlas, MissingCodePointsFallBackToTheReplacementGlyph )
{
    const UI::FFontAtlas Atlas = BakePackaged();

    const UI::FGlyph &Fallback = Atlas.FindGlyph( 0xFFFDU );
    LUMEN_CHECK_TRUE( &Atlas.FindGlyph( 0x4E2DU ) == &Fallback );
    LUMEN_CHECK_TRUE( &Atlas.FindGlyph( 0x08U ) == &Fallback );
    LUMEN_CHECK_TRUE( &Atlas.FindGlyph( 0x10FFFFU ) == &Fallback );
    LUMEN_CHECK_TRUE( &Atlas.FindGlyph( 'A' ) != &Fallback );
    LUMEN_CHECK_TRUE( Fallback.bBaked );
    LUMEN_CHECK_TRUE( Fallback.Size.X > 0.0F );
}

LUMEN_TEST( FontAtlas, TheSolidTexelIsFullyCovered )
{
    const UI::FFontAtlas Atlas = BakePackaged();

    const Maths::FVec2f Solid = Atlas.GetSolidUV();
    const UInt32 X            = static_cast<UInt32>( Solid.X * static_cast<Float32>( Atlas.GetWidth() ) );
    const UInt32 Y            = static_cast<UInt32>( Solid.Y * static_cast<Float32>( Atlas.GetHeight() ) );
    LUMEN_CHECK_TRUE( X < Atlas.GetWidth() and Y < Atlas.GetHeight() );
    LUMEN_CHECK_EQ( static_cast<UInt32>( Atlas.GetTexels()[static_cast<USize>( Y ) * Atlas.GetWidth() + X] ), 255U );
}

LUMEN_TEST( FontAtlas, ABiggerFontBakesABiggerCell )
{
    const UI::FFontAtlas Small = BakePackaged( 12U );
    const UI::FFontAtlas Large = BakePackaged( 32U );

    LUMEN_CHECK_TRUE( Large.GetAdvance() > Small.GetAdvance() );
    LUMEN_CHECK_TRUE( Large.GetLineHeight() > Small.GetLineHeight() );
    LUMEN_CHECK_TRUE( Large.GetTexels().size() > Small.GetTexels().size() );
}

LUMEN_TEST( FontAtlas, BakingTwiceGivesTheSameTexels )
{
    const UI::FFontAtlas First  = BakePackaged();
    const UI::FFontAtlas Second = BakePackaged();

    LUMEN_CHECK_EQ( First.GetWidth(), Second.GetWidth() );
    LUMEN_CHECK_EQ( First.GetHeight(), Second.GetHeight() );
    LUMEN_CHECK_TRUE( First.GetTexels().size() == Second.GetTexels().size() );
    LUMEN_CHECK_TRUE( Algo::Equal( First.GetTexels(), Second.GetTexels() ) );
}

LUMEN_TEST( FontAtlas, RefusesAnInvalidDescription )
{
    const auto NoPath = UI::FFontAtlas::Bake( {} );
    LUMEN_CHECK_HAS_ERROR( NoPath );
    LUMEN_CHECK_TRUE( NoPath.Error().Code == UI::EFontAtlasErrorCode::InvalidDesc );

    const auto TooSmallFont = UI::FFontAtlas::Bake( { .FontPath = FString( PackagedFont ), .PixelHeight = 2U } );
    LUMEN_CHECK_HAS_ERROR( TooSmallFont );
    LUMEN_CHECK_TRUE( TooSmallFont.Error().Code == UI::EFontAtlasErrorCode::InvalidDesc );

    const auto TinyTexture =
        UI::FFontAtlas::Bake( { .FontPath = FString( PackagedFont ), .PixelHeight = 16U, .MaxTextureSize = 8U } );
    LUMEN_CHECK_HAS_ERROR( TinyTexture );
    LUMEN_CHECK_TRUE( TinyTexture.Error().Code == UI::EFontAtlasErrorCode::InvalidDesc );
}

LUMEN_TEST( FontAtlas, NamesTheFileItCannotRead )
{
    const auto Missing = UI::FFontAtlas::Bake( { .FontPath = "Lumen/Fonts/DoesNotExist.ttf" } );
    LUMEN_CHECK_HAS_ERROR( Missing );
    LUMEN_CHECK_TRUE( Missing.Error().Code == UI::EFontAtlasErrorCode::FileUnreadable );
    LUMEN_CHECK_TRUE( Missing.Error().Message.find( "DoesNotExist.ttf" ) != FString::npos );
}

LUMEN_TEST( FontAtlas, RefusesBytesThatAreNotAFont )
{
    const TArray<Byte, 16U> Garbage{};
    const auto NotAFont =
        UI::FFontAtlas::BakeFromMemory( TSpan<const Byte>( Garbage.data(), Garbage.size() ), { .FontPath = "Garbage.ttf" } );
    LUMEN_CHECK_HAS_ERROR( NotAFont );
    LUMEN_CHECK_TRUE( NotAFont.Error().Code == UI::EFontAtlasErrorCode::InvalidFont );

    const auto Empty = UI::FFontAtlas::BakeFromMemory( {}, { .FontPath = "Empty.ttf" } );
    LUMEN_CHECK_HAS_ERROR( Empty );
    LUMEN_CHECK_TRUE( Empty.Error().Code == UI::EFontAtlasErrorCode::InvalidFont );
}

LUMEN_TEST( FontAtlas, ReportsAnAtlasTooSmallForTheGlyphs )
{
    const auto Tight =
        UI::FFontAtlas::Bake( { .FontPath = FString( PackagedFont ), .PixelHeight = 64U, .MaxTextureSize = 128U } );
    LUMEN_CHECK_HAS_ERROR( Tight );
    LUMEN_CHECK_TRUE( Tight.Error().Code == UI::EFontAtlasErrorCode::AtlasTooSmall );
}

LUMEN_TEST( OverlayFont, ResolvesPhysicalHeightFromArbitraryContentScales )
{
    const auto Unit       = UI::ResolveOverlayFontPixelHeight( 16U, 1.0F );
    const auto Fractional = UI::ResolveOverlayFontPixelHeight( 16U, 1.25F );
    const auto OneAndHalf = UI::ResolveOverlayFontPixelHeight( 16U, 1.5F );
    const auto Double     = UI::ResolveOverlayFontPixelHeight( 16U, 2.0F );
    LUMEN_CHECK_HAS_VALUE( Unit );
    LUMEN_CHECK_HAS_VALUE( Fractional );
    LUMEN_CHECK_HAS_VALUE( OneAndHalf );
    LUMEN_CHECK_HAS_VALUE( Double );
    LUMEN_CHECK_EQ( *Unit, 16U );
    LUMEN_CHECK_EQ( *Fractional, 20U );
    LUMEN_CHECK_EQ( *OneAndHalf, 24U );
    LUMEN_CHECK_EQ( *Double, 32U );

    LUMEN_CHECK_HAS_ERROR( UI::ResolveOverlayFontPixelHeight( 16U, 0.0F ) );
    LUMEN_CHECK_HAS_ERROR( UI::ResolveOverlayFontPixelHeight( 16U, Maths::Infinity<Float32>() ) );
    LUMEN_CHECK_HAS_ERROR( UI::ResolveOverlayFontPixelHeight( 16U, Maths::QuietNaN<Float32>() ) );
}

LUMEN_TEST( OverlayFont, LogicalMetricsDeriveFromThePhysicalAtlas )
{
    const UI::FFontAtlas Atlas  = BakePackaged( 32U );
    const UI::FOverlayFont Font = UI::MakeOverlayFont( MakeShared<const UI::FFontAtlas>( Atlas ), 2.0F, 9ULL );
    LUMEN_CHECK_EQ( Font.Advance, Atlas.GetAdvance() / 2.0F );
    LUMEN_CHECK_EQ( Font.LineHeight, Atlas.GetLineHeight() / 2.0F );
    LUMEN_CHECK_EQ( Font.Generation, 9ULL );
}

} // namespace Lumen

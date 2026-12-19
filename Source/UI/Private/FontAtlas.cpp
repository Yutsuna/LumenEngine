/**
 * @file FontAtlas.cpp
 * @brief Bakes a TrueType/OpenType font into a coverage atlas with FreeType.
 */

#include <UI/FontAtlas.hpp>

#include <Algo/ForEach.hpp>

#include <Core/NonCopyable.hpp>

#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>

#include <Maths/Scalar.hpp>

#include <String/StringUtils.hpp>

#include <ft2build.h>
#include FT_FREETYPE_H

#include <format>

/**
 * Private
 */

namespace
{

constexpr Lumen::UInt32 FirstCodePoint = 0x20U;
constexpr Lumen::UInt32 LastCodePoint  = 0x24FU;
constexpr Lumen::UInt32 CellPadding    = 1U;
constexpr Lumen::UInt32 MinPixelHeight = 4U;
constexpr Lumen::UInt32 MaxPixelHeight = 256U;
constexpr Lumen::UInt32 MinTextureSize = 64U;

/* */

/** @brief Whether the baked set holds InCodePoint: Basic Latin, Latin-1 Supplement and Latin Extended-A/B. */
constexpr Lumen::Bool IsBakedRange ( const Lumen::UInt32 InCodePoint ) noexcept
{
    return InCodePoint >= FirstCodePoint and InCodePoint <= LastCodePoint and not Lumen::IsControlCodePoint( InCodePoint );
}

/* */

/** @brief Creates an error with the given code and message. */
inline Lumen::UI::FFontAtlasError MakeAtlasError ( const Lumen::UI::EFontAtlasErrorCode InCode,
                                                   Lumen::FString InMessage ) noexcept
{
    return { .Code = InCode, .Message = std::move( InMessage ) };
}

/* */

/**
 * @struct FFreeTypeSession
 * @brief Owns the library and the face of one bake.
 */
struct FFreeTypeSession final : public Lumen::FNonCopyable
{
    FFreeTypeSession () noexcept = default;

    ~FFreeTypeSession () noexcept
    {
        if ( Face != nullptr )
        {
            FT_Done_Face( Face );
        }
        if ( Library != nullptr )
        {
            FT_Done_FreeType( Library );
        }
    }

    FT_Library Library = nullptr;
    FT_Face Face       = nullptr;
};

/* */

/**
 * @struct FRasterGlyph
 * @brief One rendered glyph waiting for its place in the atlas.
 */
struct FRasterGlyph final
{
    Lumen::UInt32 CodePoint = 0U;
    Lumen::Int32 Left       = 0;
    Lumen::Int32 Top        = 0;
    Lumen::UInt32 Width     = 0U;
    Lumen::UInt32 Height    = 0U;
    Lumen::TVector<Lumen::Byte> Coverage;
};

/* */

/** @brief Renders glyph InGlyphIndex of the sized face and copies its coverage out of FreeType's scratch bitmap. */
Lumen::Bool
Rasterize ( FT_Face InFace, const FT_UInt InGlyphIndex, const Lumen::UInt32 InCodePoint, FRasterGlyph &OutGlyph ) noexcept
{
    if ( FT_Load_Glyph( InFace, InGlyphIndex, FT_LOAD_RENDER ) != 0 ) [[unlikely]]
    {
        return false;
    }

    FT_GlyphSlot Slot = InFace->glyph;
    if ( Slot->bitmap.pixel_mode != FT_PIXEL_MODE_GRAY and Slot->bitmap.width > 0U ) [[unlikely]]
    {
        return false;
    }

    OutGlyph.CodePoint = InCodePoint;
    OutGlyph.Left      = Slot->bitmap_left;
    OutGlyph.Top       = Slot->bitmap_top;
    OutGlyph.Width     = Slot->bitmap.width;
    OutGlyph.Height    = Slot->bitmap.rows;
    OutGlyph.Coverage.assign( static_cast<Lumen::USize>( OutGlyph.Width ) * OutGlyph.Height, Lumen::Byte{ 0U } );

    /**
     * INFO: A negative pitch means bottom-up rows in memory, so the top row is read from the last stored row.
     */

    const Lumen::ISize Pitch    = static_cast<Lumen::ISize>( Slot->bitmap.pitch );
    const Lumen::ISize RowPitch = Pitch >= 0 ? Pitch : -Pitch;
    for ( Lumen::UInt32 Row = 0U; Row < OutGlyph.Height; ++Row )
    {
        const Lumen::UInt32 StoredRow   = Pitch >= 0 ? Row : OutGlyph.Height - 1U - Row;
        const Lumen::Byte *const Source = Slot->bitmap.buffer + ( static_cast<Lumen::ISize>( StoredRow ) * RowPitch );
        for ( Lumen::UInt32 Column = 0U; Column < OutGlyph.Width; ++Column )
        {
            OutGlyph.Coverage[( static_cast<Lumen::USize>( Row ) * OutGlyph.Width ) + Column] =
                static_cast<Lumen::Byte>( Source[Column] );
        }
    }
    return true;
}

/* */

/** @return InValue in 26.6 fixed point rounded up to whole pixels. */
inline Lumen::UInt32 CeilPixels ( const FT_Pos InValue ) noexcept
{
    return InValue <= 0 ? 0U : static_cast<Lumen::UInt32>( ( InValue + 63 ) >> 6 );
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::UI::FFontAtlas, Lumen::UI::FFontAtlasError>
Lumen::UI::FFontAtlas::Bake ( const FFontAtlasDesc &InDesc ) noexcept
{
    if ( InDesc.FontPath.empty() ) [[unlikely]]
    {
        return MakeUnexpected( MakeAtlasError( EFontAtlasErrorCode::InvalidDesc, "The font path is empty." ) );
    }

    Filesystem::FPath FontPath( InDesc.FontPath );
    if ( not FontPath.IsAbsolute() )
    {
        const TOptional<Filesystem::FPath> ExecutableDirectory = Filesystem::GetExecutableDirectory();
        if ( not ExecutableDirectory ) [[unlikely]]
        {
            return MakeUnexpected( MakeAtlasError(
                EFontAtlasErrorCode::FileUnreadable,
                std::format( "Cannot locate the executable directory to resolve the font '{}'.", InDesc.FontPath ) ) );
        }
        FontPath = *ExecutableDirectory / FStringView( InDesc.FontPath );
    }

    const TExpected<TVector<Byte>, Filesystem::EFileError> Bytes = Filesystem::FFile::ReadAllBytes( FontPath );
    if ( not Bytes ) [[unlikely]]
    {
        return MakeUnexpected( MakeAtlasError( EFontAtlasErrorCode::FileUnreadable,
                                               std::format( "Cannot read the font '{}'.", FontPath.ToString() ) ) );
    }
    return BakeFromMemory( TSpan<const Byte>( Bytes->data(), Bytes->size() ), InDesc );
}

/* */

Lumen::TExpected<Lumen::UI::FFontAtlas, Lumen::UI::FFontAtlasError>
Lumen::UI::FFontAtlas::BakeFromMemory ( const TSpan<const Byte> InFontBytes, const FFontAtlasDesc &InDesc ) noexcept
{
    if ( InDesc.PixelHeight < MinPixelHeight or InDesc.PixelHeight > MaxPixelHeight ) [[unlikely]]
    {
        return MakeUnexpected( MakeAtlasError( EFontAtlasErrorCode::InvalidDesc,
                                               std::format( "The font height {} is outside [{}, {}] pixels.", InDesc.PixelHeight,
                                                            MinPixelHeight, MaxPixelHeight ) ) );
    }
    if ( InDesc.MaxTextureSize < MinTextureSize ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeAtlasError( EFontAtlasErrorCode::InvalidDesc, std::format( "The maximum atlas size {} is below {} texels.",
                                                                           InDesc.MaxTextureSize, MinTextureSize ) ) );
    }

    FFreeTypeSession Session;
    if ( FT_Init_FreeType( &Session.Library ) != 0 ) [[unlikely]]
    {
        return MakeUnexpected( MakeAtlasError( EFontAtlasErrorCode::InvalidFont, "FreeType failed to initialize." ) );
    }
    if ( InFontBytes.empty() or FT_New_Memory_Face( Session.Library, reinterpret_cast<const FT_Byte *>( InFontBytes.data() ),
                                                    static_cast<FT_Long>( InFontBytes.size() ), 0, &Session.Face ) != 0 )
        [[unlikely]]
    {
        return MakeUnexpected( MakeAtlasError( EFontAtlasErrorCode::InvalidFont,
                                               std::format( "'{}' is not a font FreeType can read.", InDesc.FontPath ) ) );
    }
    if ( FT_Set_Pixel_Sizes( Session.Face, 0U, InDesc.PixelHeight ) != 0 ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeAtlasError( EFontAtlasErrorCode::InvalidFont,
                            std::format( "'{}' has no scalable outline at {} pixels.", InDesc.FontPath, InDesc.PixelHeight ) ) );
    }

    FT_Face Face                = Session.Face;
    const FT_Size_Metrics &Size = Face->size->metrics;
    const UInt32 Ascent         = CeilPixels( Size.ascender );
    const UInt32 Descent        = CeilPixels( -Size.descender );
    const UInt32 LineHeight     = Maths::Max( CeilPixels( Size.height ), Ascent + Descent );

    /**
     * INFO: A monospace font gives every glyph the same advance, so the 'M' advance stands for all of them.
     */
    if ( FT_Load_Char( Face, 'M', FT_LOAD_DEFAULT ) != 0 ) [[unlikely]]
    {
        return MakeUnexpected( MakeAtlasError(
            EFontAtlasErrorCode::InvalidFont, std::format( "'{}' has no 'M' glyph to measure its advance.", InDesc.FontPath ) ) );
    }
    const UInt32 Advance = CeilPixels( Face->glyph->advance.x );
    if ( Advance == 0U or LineHeight == 0U ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeAtlasError( EFontAtlasErrorCode::InvalidFont,
                            std::format( "'{}' reports an empty cell at {} pixels.", InDesc.FontPath, InDesc.PixelHeight ) ) );
    }

    TVector<FRasterGlyph> Rasters;
    Rasters.reserve( LastCodePoint - FirstCodePoint + 2U );
    for ( UInt32 CodePoint = FirstCodePoint; CodePoint <= LastCodePoint; ++CodePoint )
    {
        const FT_UInt GlyphIndex = IsBakedRange( CodePoint ) ? FT_Get_Char_Index( Face, CodePoint ) : 0U;
        if ( GlyphIndex == 0U )
        {
            continue;
        }
        FRasterGlyph Raster;
        if ( Rasterize( Face, GlyphIndex, CodePoint, Raster ) )
        {
            Rasters.push_back( std::move( Raster ) );
        }
    }

    /**
     * INFO: The fallback is the font's replacement character, or glyph zero (its missing-glyph box) without one.
     */
    FRasterGlyph FallbackRaster;
    if ( not Rasterize( Face, FT_Get_Char_Index( Face, Lumen::ReplacementPoint ), Lumen::ReplacementPoint, FallbackRaster ) )
        [[unlikely]]
    {
        return MakeUnexpected( MakeAtlasError( EFontAtlasErrorCode::InvalidFont,
                                               std::format( "'{}' has no usable fallback glyph.", InDesc.FontPath ) ) );
    }

    UInt32 CellWidth  = Advance;
    UInt32 CellHeight = LineHeight;
    Algo::ForEach( Rasters, [&CellWidth, &CellHeight] ( const FRasterGlyph &InRaster ) noexcept
    {
        CellWidth  = Maths::Max( CellWidth, InRaster.Width );
        CellHeight = Maths::Max( CellHeight, InRaster.Height );
    } );
    CellWidth  = Maths::Max( Maths::Max( CellWidth, FallbackRaster.Width ), 1U ) + ( 2U * CellPadding );
    CellHeight = Maths::Max( Maths::Max( CellHeight, FallbackRaster.Height ), 1U ) + ( 2U * CellPadding );

    /**
     * INFO: Cell zero is the fully covered block; the glyph cells follow, the fallback last.
     */
    const USize CellCount = Rasters.size() + 2ULL;
    const UInt32 Columns  = Maths::Max( 1U, Maths::Min( InDesc.MaxTextureSize / CellWidth,
                                                        static_cast<UInt32>( Maths::Ceil( Maths::Sqrt(
                                                            static_cast<Float64>( CellCount ) * CellHeight / CellWidth ) ) ) ) );
    const UInt32 Rows     = static_cast<UInt32>( ( CellCount + Columns - 1U ) / Columns );

    FFontAtlas Atlas;
    Atlas.Width  = Columns * CellWidth;
    Atlas.Height = Rows * CellHeight;
    if ( Atlas.Width > InDesc.MaxTextureSize or Atlas.Height > InDesc.MaxTextureSize ) [[unlikely]]
    {
        return MakeUnexpected(
            MakeAtlasError( EFontAtlasErrorCode::AtlasTooSmall,
                            std::format( "'{}' at {} pixels needs a {}x{} atlas, above the {} limit.", InDesc.FontPath,
                                         InDesc.PixelHeight, Atlas.Width, Atlas.Height, InDesc.MaxTextureSize ) ) );
    }

    Atlas.Texels.assign( static_cast<USize>( Atlas.Width ) * Atlas.Height, Byte{ 0U } );
    Atlas.Advance    = static_cast<Float32>( Advance );
    Atlas.LineHeight = static_cast<Float32>( LineHeight );
    Atlas.Glyphs.assign( LastCodePoint - FirstCodePoint + 1U, FGlyph{} );

    const Float32 InverseWidth  = 1.0F / static_cast<Float32>( Atlas.Width );
    const Float32 InverseHeight = 1.0F / static_cast<Float32>( Atlas.Height );

    for ( UInt32 Row = 0U; Row < CellHeight; ++Row )
    {
        for ( UInt32 Column = 0U; Column < CellWidth; ++Column )
        {
            Atlas.Texels[( static_cast<USize>( Row ) * Atlas.Width ) + Column] = Byte{ 255U };
        }
    }
    Atlas.SolidUV = { ( static_cast<Float32>( CellWidth ) * 0.5F ) * InverseWidth,
                      ( static_cast<Float32>( CellHeight ) * 0.5F ) * InverseHeight };

    const auto Place = [&] ( const FRasterGlyph &InRaster, const USize InCellIndex, FGlyph &OutGlyph ) noexcept
    {
        const UInt32 OriginX = ( static_cast<UInt32>( InCellIndex % Columns ) * CellWidth ) + CellPadding;
        const UInt32 OriginY = ( static_cast<UInt32>( InCellIndex / Columns ) * CellHeight ) + CellPadding;
        for ( UInt32 Row = 0U; Row < InRaster.Height; ++Row )
        {
            for ( UInt32 Column = 0U; Column < InRaster.Width; ++Column )
            {
                Atlas.Texels[( static_cast<USize>( OriginY + Row ) * Atlas.Width ) + OriginX + Column] =
                    InRaster.Coverage[( static_cast<USize>( Row ) * InRaster.Width ) + Column];
            }
        }
        OutGlyph.UVMin  = { static_cast<Float32>( OriginX ) * InverseWidth, static_cast<Float32>( OriginY ) * InverseHeight };
        OutGlyph.UVMax  = { static_cast<Float32>( OriginX + InRaster.Width ) * InverseWidth,
                            static_cast<Float32>( OriginY + InRaster.Height ) * InverseHeight };
        OutGlyph.Offset = { static_cast<Float32>( InRaster.Left ),
                            static_cast<Float32>( static_cast<Int32>( Ascent ) - InRaster.Top ) };
        OutGlyph.Size   = { static_cast<Float32>( InRaster.Width ), static_cast<Float32>( InRaster.Height ) };
        OutGlyph.bBaked = true;
    };

    USize CellIndex = 1ULL;
    for ( const FRasterGlyph &Raster : Rasters )
    {
        Place( Raster, CellIndex++, Atlas.Glyphs[Raster.CodePoint - FirstCodePoint] );
    }
    Place( FallbackRaster, CellIndex, Atlas.FallbackGlyph );
    Atlas.GlyphCount = Rasters.size() + 1ULL;
    return Atlas;
}

/* */

Lumen::UInt32 Lumen::UI::FFontAtlas::GetWidth () const noexcept
{
    return Width;
}

/* */

Lumen::UInt32 Lumen::UI::FFontAtlas::GetHeight () const noexcept
{
    return Height;
}

/* */

Lumen::TSpan<const Lumen::Byte> Lumen::UI::FFontAtlas::GetTexels () const noexcept
{
    return { Texels.data(), Texels.size() };
}

/* */

Lumen::Float32 Lumen::UI::FFontAtlas::GetAdvance () const noexcept
{
    return Advance;
}

/* */

Lumen::Float32 Lumen::UI::FFontAtlas::GetLineHeight () const noexcept
{
    return LineHeight;
}

/* */

Lumen::Maths::FVec2f Lumen::UI::FFontAtlas::GetSolidUV () const noexcept
{
    return SolidUV;
}

/* */

Lumen::Bool Lumen::UI::FFontAtlas::HasGlyph ( const UInt32 InCodePoint ) const noexcept
{
    return IsBakedRange( InCodePoint ) and InCodePoint - FirstCodePoint < Glyphs.size() and
           Glyphs[InCodePoint - FirstCodePoint].bBaked;
}

/* */

const Lumen::UI::FGlyph &Lumen::UI::FFontAtlas::FindGlyph ( const UInt32 InCodePoint ) const noexcept
{
    return HasGlyph( InCodePoint ) ? Glyphs[InCodePoint - FirstCodePoint] : FallbackGlyph;
}

/* */

Lumen::USize Lumen::UI::FFontAtlas::GetGlyphCount () const noexcept
{
    return GlyphCount;
}

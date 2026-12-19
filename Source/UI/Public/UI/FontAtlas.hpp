/**
 * @file FontAtlas.hpp
 * @brief A baked monospace font: one single-channel coverage texture and the glyph metrics to lay text out.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Maths/Vec.hpp>

#include <Memory/Span.hpp>

#include <String/String.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace UI
{

    /**
     * @enum EFontAtlasErrorCode
     * @brief Why a font could not be baked.
     */
    enum class EFontAtlasErrorCode : UInt8
    {
        InvalidDesc,
        FileUnreadable,
        InvalidFont,
        AtlasTooSmall,
    };

    /**
     * @struct FFontAtlasError
     * @brief Structured bake failure: category plus the file, size or glyph that caused it.
     */
    struct FFontAtlasError final
    {
        EFontAtlasErrorCode Code = EFontAtlasErrorCode::InvalidDesc;
        FString Message;
    };

    /**
     * @struct FFontAtlasDesc
     * @brief Inputs of a bake.
     */
    struct FFontAtlasDesc final
    {
        /**
         * INFO: Absolute path, or relative to the executable directory (where the packaged content lives).
         */
        FString FontPath;
        UInt32 PixelHeight = 16U;

        /**
         * INFO: Largest side of the atlas texture; the bake fails rather than exceed it.
         */
        UInt32 MaxTextureSize = 2048U;
    };

    /**
     * @struct FGlyph
     * @brief Where one glyph sits in the atlas and how it hangs from the pen position.
     */
    struct FGlyph final
    {
        Maths::FVec2f UVMin;
        Maths::FVec2f UVMax;

        /**
         * INFO: Pixels from the pen (left of the cell, top of the line) to the top-left of the bitmap.
         */
        Maths::FVec2f Offset;

        /**
         * INFO: Bitmap size in pixels; zero for blanks such as the space.
         */
        Maths::FVec2f Size;
        Bool bBaked = false;
    };

    /**
     * @class FFontAtlas
     * @brief Coverage atlas (R8) of a monospace font with its glyph table.
     * @details Baked ranges: Basic Latin, Latin-1 Supplement and Latin Extended-A/B (U+0020..U+024F, the control
     *          range excluded). Any other code point resolves to U+FFFD, or to the font's missing-glyph box when
     *          the font has none. One texel of the atlas is fully covered: solid shapes sample it, so rectangles
     *          and glyphs share one pipeline. Immutable once baked.
     */
    class FFontAtlas final
    {
    public:

        /** @brief Reads InDesc.FontPath and bakes it. */
        [[nodiscard]] static TExpected<FFontAtlas, FFontAtlasError> Bake ( const FFontAtlasDesc &InDesc ) noexcept;

        /** @brief Bakes font file bytes; InDesc.FontPath only names the font in error messages. */
        [[nodiscard]] static TExpected<FFontAtlas, FFontAtlasError> BakeFromMemory ( TSpan<const Byte> InFontBytes,
                                                                                     const FFontAtlasDesc &InDesc ) noexcept;

    public:

        [[nodiscard]] UInt32 GetWidth () const noexcept;
        [[nodiscard]] UInt32 GetHeight () const noexcept;

        /** @return Width * Height bytes, one coverage value per texel, rows top to bottom. */
        [[nodiscard]] TSpan<const Byte> GetTexels () const noexcept;

        /** @return The pen advance shared by every glyph, in pixels. */
        [[nodiscard]] Float32 GetAdvance () const noexcept;

        /** @return Distance between two baselines, in pixels. */
        [[nodiscard]] Float32 GetLineHeight () const noexcept;

        /** @return UV of a fully covered texel (center of the reserved block). */
        [[nodiscard]] Maths::FVec2f GetSolidUV () const noexcept;

        [[nodiscard]] Bool HasGlyph ( UInt32 InCodePoint ) const noexcept;

        /** @return The glyph of InCodePoint, or the fallback glyph when it is not baked. */
        [[nodiscard]] const FGlyph &FindGlyph ( UInt32 InCodePoint ) const noexcept;

        /** @return Number of baked code points (the fallback included once). */
        [[nodiscard]] USize GetGlyphCount () const noexcept;

    private:

        FFontAtlas () noexcept = default;

    private:

        UInt32 Width       = 0U;
        UInt32 Height      = 0U;
        Float32 Advance    = 0.0F;
        Float32 LineHeight = 0.0F;
        Maths::FVec2f SolidUV;
        TVector<Byte> Texels;
        TVector<FGlyph> Glyphs; /**< Indexed by code point - FirstCodePoint. */
        FGlyph FallbackGlyph;
        USize GlyphCount = 0ULL;
    };

} // namespace UI

} // namespace Lumen

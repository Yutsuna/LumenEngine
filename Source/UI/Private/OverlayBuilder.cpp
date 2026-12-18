/**
 * @file OverlayBuilder.cpp
 * @brief Overlay geometry recording.
 */

#include <UI/OverlayBuilder.hpp>

#include <OverlayRect.hpp>

#include <Maths/Scalar.hpp>

#include <String/StringUtils.hpp>

#include <cmath>
#include <limits>

/**
 * Private
 */

namespace
{

constexpr Lumen::UInt32 TabCells         = 4U;
constexpr Lumen::UInt32 ReplacementPoint = 0xFFFDU;

/* */

/** @return The largest whole pixel not above InValue. */
[[nodiscard]] Lumen::Float32 FloorToPixel ( const Lumen::Float32 InValue ) noexcept
{
    /**
     * INFO: NaN collapses to zero and out-of-range coordinates clamp to the nearest pixel, so caller-supplied
     *       pen positions outside Int32 range degrade instead of hitting UB.
     */
    const Lumen::Float32 Floored = std::floor( InValue );
    if ( std::isnan( Floored ) )
    {
        return 0.0F;
    }
    constexpr Lumen::Float32 MinPixel = static_cast<Lumen::Float32>( std::numeric_limits<Lumen::Int32>::min() );
    constexpr Lumen::Float32 MaxPixel = static_cast<Lumen::Float32>( std::numeric_limits<Lumen::Int32>::max() );
    return Lumen::Maths::Clamp( Floored, MinPixel, MaxPixel );
}

/* */

/** @return The whole pixel nearest to InValue: glyph quads on pixel centers stay crisp. */
[[nodiscard]] Lumen::Float32 SnapToPixel ( const Lumen::Float32 InValue ) noexcept
{
    return FloorToPixel( InValue + 0.5F );
}

/* */

[[nodiscard]] Lumen::Bool SameRect ( const Lumen::FRenderRect2D &InLeft, const Lumen::FRenderRect2D &InRight ) noexcept
{
    return InLeft.X == InRight.X and InLeft.Y == InRight.Y and InLeft.Width == InRight.Width and InLeft.Height == InRight.Height;
}

} // namespace

/**
 * Public
 */

Lumen::UI::FOverlayBuilder::FOverlayBuilder ( const FFontAtlas &InAtlas ) noexcept : Atlas( &InAtlas )
{
    /* */
}

/* */

void Lumen::UI::FOverlayBuilder::Reset () noexcept
{
    Frame.Clear();
    ScissorStack.clear();
}

/* */

void Lumen::UI::FOverlayBuilder::AddRect ( const Maths::FVec2f &InPosition,
                                           const Maths::FVec2f &InSize,
                                           const Maths::FVec4f &InColor ) noexcept
{
    if ( InSize.X <= 0.0F or InSize.Y <= 0.0F or InColor.W <= 0.0F )
    {
        return;
    }

    const Maths::FVec2f Solid = Atlas->GetSolidUV();
    const Maths::FVec4f Premultiplied{ InColor.X * InColor.W, InColor.Y * InColor.W, InColor.Z * InColor.W, InColor.W };
    AppendQuad( InPosition, InPosition + InSize, Solid, Solid, Premultiplied );
}

/* */

Lumen::Float32 Lumen::UI::FOverlayBuilder::AddText ( const Maths::FVec2f &InPosition,
                                                     const FStringView InText,
                                                     const Maths::FVec4f &InColor ) noexcept
{
    const Float32 Advance    = Atlas->GetAdvance();
    const Float32 LineHeight = Atlas->GetLineHeight();
    const Maths::FVec4f Premultiplied{ InColor.X * InColor.W, InColor.Y * InColor.W, InColor.Z * InColor.W, InColor.W };

    Float32 PenX = InPosition.X;
    Float32 PenY = InPosition.Y;
    for ( USize Offset = 0ULL; Offset < InText.size(); )
    {
        const TOptional<UInt32> Decoded = DecodeUTF8( InText, Offset );
        const UInt32 CodePoint          = Decoded.ValueOr( ReplacementPoint );

        if ( CodePoint == static_cast<UInt32>( '\n' ) )
        {
            PenX = InPosition.X;
            PenY += LineHeight;
            continue;
        }
        if ( CodePoint == static_cast<UInt32>( '\t' ) )
        {
            const Float32 TabWidth = Advance * static_cast<Float32>( TabCells );
            PenX                   = InPosition.X + TabWidth * ( FloorToPixel( ( PenX - InPosition.X ) / TabWidth ) + 1.0F );
            continue;
        }

        const FGlyph &Glyph = Atlas->FindGlyph( CodePoint );
        if ( Glyph.Size.X > 0.0F and Glyph.Size.Y > 0.0F and InColor.W > 0.0F )
        {
            const Maths::FVec2f Min{ SnapToPixel( PenX + Glyph.Offset.X ), SnapToPixel( PenY + Glyph.Offset.Y ) };
            AppendQuad( Min, Min + Glyph.Size, Glyph.UVMin, Glyph.UVMax, Premultiplied );
        }
        PenX += Advance;
    }
    return PenX;
}

/* */

Lumen::Float32 Lumen::UI::FOverlayBuilder::MeasureText ( const FStringView InText ) const noexcept
{
    const Float32 Advance = Atlas->GetAdvance();
    Float32 Longest       = 0.0F;
    Float32 Current       = 0.0F;
    for ( USize Offset = 0ULL; Offset < InText.size(); )
    {
        const TOptional<UInt32> Decoded = DecodeUTF8( InText, Offset );
        const UInt32 CodePoint          = Decoded.ValueOr( ReplacementPoint );
        if ( CodePoint == static_cast<UInt32>( '\n' ) )
        {
            Current = 0.0F;
        }
        else if ( CodePoint == static_cast<UInt32>( '\t' ) )
        {
            const Float32 TabWidth = Advance * static_cast<Float32>( TabCells );
            Current                = TabWidth * ( FloorToPixel( Current / TabWidth ) + 1.0F );
        }
        else
        {
            Current += Advance;
        }
        Longest = Maths::Max( Longest, Current );
    }
    return Longest;
}

/* */

void Lumen::UI::FOverlayBuilder::PushScissor ( const FRenderRect2D &InRect ) noexcept
{
    ScissorStack.push_back( ScissorStack.empty() ? InRect : IntersectRects( ScissorStack.back(), InRect ) );
}

/* */

void Lumen::UI::FOverlayBuilder::PopScissor () noexcept
{
    if ( not ScissorStack.empty() )
    {
        ScissorStack.pop_back();
    }
}

/* */

const Lumen::UI::FRenderOverlayFrame &Lumen::UI::FOverlayBuilder::GetFrame () const noexcept
{
    return Frame;
}

/* */

Lumen::UI::FRenderOverlayFrame &Lumen::UI::FOverlayBuilder::GetMutableFrame () noexcept
{
    return Frame;
}

/**
 * Private
 */

void Lumen::UI::FOverlayBuilder::AppendQuad ( const Maths::FVec2f &InMin,
                                              const Maths::FVec2f &InMax,
                                              const Maths::FVec2f &InUVMin,
                                              const Maths::FVec2f &InUVMax,
                                              const Maths::FVec4f &InPremultipliedColor ) noexcept
{
    const Bool bScissored       = not ScissorStack.empty();
    const FRenderRect2D Scissor = bScissored ? ScissorStack.back() : FRenderRect2D{};

    /**
     * INFO: A quad extends the last draw while the scissor stays the same; any change starts a new one.
     */
    const Bool bExtendsLast = not Frame.Draws.empty() and Frame.Draws.back().bScissored == bScissored and
                              ( not bScissored or SameRect( Frame.Draws.back().Scissor, Scissor ) );
    if ( not bExtendsLast )
    {
        Frame.Draws.push_back( { .FirstIndex = static_cast<UInt32>( Frame.Indices.size() ),
                                 .IndexCount = 0U,
                                 .Scissor    = Scissor,
                                 .bScissored = bScissored } );
    }

    const UInt32 FirstVertex = static_cast<UInt32>( Frame.Vertices.size() );
    Frame.Vertices.push_back( { { InMin.X, InMin.Y }, { InUVMin.X, InUVMin.Y }, InPremultipliedColor } );
    Frame.Vertices.push_back( { { InMax.X, InMin.Y }, { InUVMax.X, InUVMin.Y }, InPremultipliedColor } );
    Frame.Vertices.push_back( { { InMin.X, InMax.Y }, { InUVMin.X, InUVMax.Y }, InPremultipliedColor } );
    Frame.Vertices.push_back( { { InMax.X, InMax.Y }, { InUVMax.X, InUVMax.Y }, InPremultipliedColor } );

    constexpr UInt32 QuadIndices[6] = { 0U, 1U, 2U, 2U, 1U, 3U };
    for ( const UInt32 QuadIndex : QuadIndices )
    {
        Frame.Indices.push_back( FirstVertex + QuadIndex );
    }
    Frame.Draws.back().IndexCount += 6U;
}

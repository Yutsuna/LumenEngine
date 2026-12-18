/**
 * @file OverlayBuilder.cpp
 * @brief Overlay geometry recording.
 */

#include <UI/OverlayBuilder.hpp>

#include <Maths/Scalar.hpp>

#include <String/StringUtils.hpp>

/**
 * Private
 */

namespace
{

constexpr Lumen::UInt32 TabCells = 4U;

/* */

/** @return The largest whole pixel not above InValue. */
Lumen::Float32 FloorToPixel ( const Lumen::Float32 InValue ) noexcept
{
    /**
     * INFO: NaN collapses to zero and out-of-range coordinates clamp to the nearest pixel, so caller-supplied
     *       pen positions outside Int32 range degrade instead of hitting UB.
     */
    const Lumen::Float32 Floored = Lumen::Maths::Floor( InValue );
    if ( Lumen::Maths::IsNaN( Floored ) )
    {
        return 0.0F;
    }
    constexpr Lumen::Float32 MinPixel = static_cast<Lumen::Float32>( Lumen::Maths::MinValue<Lumen::Int32> );
    constexpr Lumen::Float32 MaxPixel = static_cast<Lumen::Float32>( Lumen::Maths::MaxValue<Lumen::Int32> );
    return Lumen::Maths::Clamp( Floored, MinPixel, MaxPixel );
}

/* */

/** @return The whole pixel nearest to InValue: glyph quads on pixel centers stay crisp. */
Lumen::Float32 SnapToPixel ( const Lumen::Float32 InValue ) noexcept
{
    return FloorToPixel( InValue + 0.5F );
}

/* */

/** @return InRect converted from logical UI units to a whole physical-pixel rectangle. */
Lumen::FRenderRect2D ScaleRect ( const Lumen::FRenderRect2D &InRect, const Lumen::Float32 InScale ) noexcept
{
    const Lumen::Int32 Left = static_cast<Lumen::Int32>( FloorToPixel( static_cast<Lumen::Float32>( InRect.X ) * InScale ) );
    const Lumen::Int32 Top  = static_cast<Lumen::Int32>( FloorToPixel( static_cast<Lumen::Float32>( InRect.Y ) * InScale ) );
    const Lumen::Float64 RightLogical  = static_cast<Lumen::Float64>( InRect.X ) + static_cast<Lumen::Float64>( InRect.Width );
    const Lumen::Float64 BottomLogical = static_cast<Lumen::Float64>( InRect.Y ) + static_cast<Lumen::Float64>( InRect.Height );
    const Lumen::Int64 Right           = static_cast<Lumen::Int64>(
        FloorToPixel( static_cast<Lumen::Float32>( RightLogical * static_cast<Lumen::Float64>( InScale ) ) ) );
    const Lumen::Int64 Bottom = static_cast<Lumen::Int64>(
        FloorToPixel( static_cast<Lumen::Float32>( BottomLogical * static_cast<Lumen::Float64>( InScale ) ) ) );
    const Lumen::Int64 Width  = Lumen::Maths::Max<Lumen::Int64>( 0, Right - Left );
    const Lumen::Int64 Height = Lumen::Maths::Max<Lumen::Int64>( 0, Bottom - Top );
    return { .X     = Left,
             .Y     = Top,
             .Width = static_cast<Lumen::UInt32>(
                 Lumen::Maths::Min( Width, static_cast<Lumen::Int64>( Lumen::Maths::MaxValue<Lumen::UInt32> ) ) ),
             .Height = static_cast<Lumen::UInt32>(
                 Lumen::Maths::Min( Height, static_cast<Lumen::Int64>( Lumen::Maths::MaxValue<Lumen::UInt32> ) ) ) };
}

/* */

} // namespace

/**
 * Public
 */

Lumen::UI::FOverlayBuilder::FOverlayBuilder ( const FOverlayFont &InFont ) noexcept : Font( InFont )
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
                                           const Maths::FColor &InColor ) noexcept
{
    if ( InSize.X <= 0.0F or InSize.Y <= 0.0F or InColor.W <= 0.0F )
    {
        return;
    }

    const Maths::FVec2f Solid      = Font.Atlas->GetSolidUV();
    const Maths::FColor SolidColor = InColor.Premultiplied();
    AppendQuad( InPosition * Font.ContentScale, ( InPosition + InSize ) * Font.ContentScale, Solid, Solid, SolidColor, SolidColor,
                SolidColor, SolidColor );
}

/* */

void Lumen::UI::FOverlayBuilder::AddVerticalGradient ( const Maths::FVec2f &InPosition,
                                                       const Maths::FVec2f &InSize,
                                                       const Maths::FColor &InTop,
                                                       const Maths::FColor &InBottom ) noexcept
{
    if ( InSize.X <= 0.0F or InSize.Y <= 0.0F or ( InTop.W <= 0.0F and InBottom.W <= 0.0F ) )
    {
        return;
    }

    const Maths::FVec2f Solid       = Font.Atlas->GetSolidUV();
    const Maths::FColor TopColor    = InTop.Premultiplied();
    const Maths::FColor BottomColor = InBottom.Premultiplied();
    AppendQuad( InPosition * Font.ContentScale, ( InPosition + InSize ) * Font.ContentScale, Solid, Solid, TopColor, TopColor,
                BottomColor, BottomColor );
}

/* */

void Lumen::UI::FOverlayBuilder::AddHorizontalGradient ( const Maths::FVec2f &InPosition,
                                                         const Maths::FVec2f &InSize,
                                                         const Maths::FColor &InLeft,
                                                         const Maths::FColor &InRight ) noexcept
{
    if ( InSize.X <= 0.0F or InSize.Y <= 0.0F or ( InLeft.W <= 0.0F and InRight.W <= 0.0F ) )
    {
        return;
    }

    const Maths::FVec2f Solid      = Font.Atlas->GetSolidUV();
    const Maths::FColor LeftColor  = InLeft.Premultiplied();
    const Maths::FColor RightColor = InRight.Premultiplied();
    AppendQuad( InPosition * Font.ContentScale, ( InPosition + InSize ) * Font.ContentScale, Solid, Solid, LeftColor, RightColor,
                LeftColor, RightColor );
}

/* */

Lumen::Float32 Lumen::UI::FOverlayBuilder::AddText ( const Maths::FVec2f &InPosition,
                                                     const FStringView InText,
                                                     const Maths::FColor &InColor ) noexcept
{
    const Float32 Advance             = Font.Advance;
    const Float32 LineHeight          = Font.LineHeight;
    const Maths::FColor Premultiplied = InColor.Premultiplied();

    Float32 PenX = InPosition.X;
    Float32 PenY = InPosition.Y;

    for ( USize Offset = 0ULL; Offset < InText.size(); )
    {
        const TOptional<UInt32> Decoded = DecodeUTF8( InText, Offset );
        const UInt32 CodePoint          = Decoded.ValueOr( Lumen::ReplacementPoint );

        if ( CodePoint == static_cast<UInt32>( '\n' ) )
        {
            PenX = InPosition.X;
            PenY += LineHeight;
            continue;
        }
        if ( CodePoint == static_cast<UInt32>( '\t' ) )
        {
            const Float32 TabWidth = Advance * static_cast<Float32>( TabCells );
            PenX                   = InPosition.X + ( TabWidth * ( FloorToPixel( ( PenX - InPosition.X ) / TabWidth ) + 1.0F ) );
            continue;
        }

        const FGlyph &Glyph = Font.Atlas->FindGlyph( CodePoint );
        if ( Glyph.Size.X > 0.0F and Glyph.Size.Y > 0.0F and InColor.W > 0.0F )
        {
            const Maths::FVec2f Min{ SnapToPixel( ( PenX * Font.ContentScale ) + Glyph.Offset.X ),
                                     SnapToPixel( ( PenY * Font.ContentScale ) + Glyph.Offset.Y ) };
            AppendQuad( Min, Min + Glyph.Size, Glyph.UVMin, Glyph.UVMax, Premultiplied, Premultiplied, Premultiplied,
                        Premultiplied );
        }
        PenX += Advance;
    }
    return PenX;
}

/* */

Lumen::Float32 Lumen::UI::FOverlayBuilder::MeasureText ( const FStringView InText ) const noexcept
{
    const Float32 Advance = Font.Advance;
    Float32 Longest       = 0.0F;
    Float32 Current       = 0.0F;

    for ( USize Offset = 0ULL; Offset < InText.size(); )
    {
        const TOptional<UInt32> Decoded = DecodeUTF8( InText, Offset );
        const UInt32 CodePoint          = Decoded.ValueOr( Lumen::ReplacementPoint );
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

Lumen::Float32 Lumen::UI::FOverlayBuilder::GetAdvance () const noexcept
{
    return Font.Advance;
}

/* */

Lumen::Float32 Lumen::UI::FOverlayBuilder::GetLineHeight () const noexcept
{
    return Font.LineHeight;
}

/* */

Lumen::UInt64 Lumen::UI::FOverlayBuilder::GetFontGeneration () const noexcept
{
    return Font.Generation;
}

/* */

void Lumen::UI::FOverlayBuilder::PushScissor ( const FRenderRect2D &InRect ) noexcept
{
    const FRenderRect2D PhysicalRect = ScaleRect( InRect, Font.ContentScale );
    ScissorStack.push_back( ScissorStack.empty() ? PhysicalRect : ScissorStack.back().Intersect( PhysicalRect ) );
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
                                              const Maths::FColor &InTopLeftColor,
                                              const Maths::FColor &InTopRightColor,
                                              const Maths::FColor &InBottomLeftColor,
                                              const Maths::FColor &InBottomRightColor ) noexcept
{
    const Bool bScissored       = not ScissorStack.empty();
    const FRenderRect2D Scissor = bScissored ? ScissorStack.back() : FRenderRect2D{};

    /**
     * INFO: A quad extends the last draw while the scissor stays the same; any change starts a new one.
     */
    const Bool bExtendsLast = not Frame.Draws.empty() and Frame.Draws.back().bScissored == bScissored and
                              ( not bScissored or Frame.Draws.back().Scissor == Scissor );
    if ( not bExtendsLast )
    {
        Frame.Draws.push_back( {
            .FirstIndex = static_cast<UInt32>( Frame.Indices.size() ),
            .IndexCount = 0U,
            .Scissor    = Scissor,
            .bScissored = bScissored,
        } );
    }

    const UInt32 FirstVertex = static_cast<UInt32>( Frame.Vertices.size() );
    Frame.Vertices.push_back( { .Position = { InMin.X, InMin.Y }, .UV = { InUVMin.X, InUVMin.Y }, .Color = InTopLeftColor } );
    Frame.Vertices.push_back( { .Position = { InMax.X, InMin.Y }, .UV = { InUVMax.X, InUVMin.Y }, .Color = InTopRightColor } );
    Frame.Vertices.push_back( { .Position = { InMin.X, InMax.Y }, .UV = { InUVMin.X, InUVMax.Y }, .Color = InBottomLeftColor } );
    Frame.Vertices.push_back( { .Position = { InMax.X, InMax.Y }, .UV = { InUVMax.X, InUVMax.Y }, .Color = InBottomRightColor } );

    constexpr UInt32 QuadIndices[6] = { 0U, 1U, 2U, 2U, 1U, 3U };
    Algo::ForEach( QuadIndices, [&] ( const UInt32 QuadIndex )
    {
        Frame.Indices.push_back( FirstVertex + QuadIndex );
    } );
    Frame.Draws.back().IndexCount += 6U;
}

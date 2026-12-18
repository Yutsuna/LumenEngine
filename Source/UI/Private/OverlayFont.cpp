/**
 * @file OverlayFont.cpp
 * @brief DPI scaling and logical metrics for overlay fonts.
 */

#include <UI/OverlayFont.hpp>

#include <Maths/Scalar.hpp>

#include <format>

Lumen::TExpected<Lumen::UInt32, Lumen::UI::FFontAtlasError>
Lumen::UI::ResolveOverlayFontPixelHeight ( const UInt32 InLogicalPixelHeight, const Float32 InContentScale ) noexcept
{
    if ( InContentScale <= 0.0F or not Maths::IsFinite( InContentScale ) ) [[unlikely]]
    {
        return MakeUnexpected(
            FFontAtlasError{ EFontAtlasErrorCode::InvalidDesc,
                             std::format( "The overlay content scale {} is not positive and finite.", InContentScale ) } );
    }

    const Float64 PhysicalHeight = static_cast<Float64>( InLogicalPixelHeight ) * static_cast<Float64>( InContentScale );
    const Float64 Rounded        = Maths::Floor( PhysicalHeight + 0.5 );
    if ( Rounded < 1.0 or Rounded > static_cast<Float64>( Maths::MaxValue<UInt32> ) ) [[unlikely]]
    {
        return MakeUnexpected(
            FFontAtlasError{ EFontAtlasErrorCode::InvalidDesc,
                             std::format( "The logical font height {} at content scale {} is outside the physical integer range.",
                                          InLogicalPixelHeight, InContentScale ) } );
    }
    return static_cast<UInt32>( Rounded );
}

/* */

Lumen::UI::FOverlayFont Lumen::UI::MakeOverlayFont ( TSharedPtr<const FFontAtlas> InAtlas,
                                                     const Float32 InContentScale,
                                                     const UInt64 InGeneration ) noexcept
{
    FOverlayFont Font;
    Font.Atlas        = std::move( InAtlas );
    Font.ContentScale = InContentScale;
    Font.Generation   = InGeneration;
    if ( Font.Atlas )
    {
        Font.Advance    = Font.Atlas->GetAdvance() / InContentScale;
        Font.LineHeight = Font.Atlas->GetLineHeight() / InContentScale;
    }
    return Font;
}

/**
 * @file DebugDisplayPainter.cpp
 * @brief Debug display drawing.
 */

#include <View/DebugDisplayPainter.hpp>

#include <Algo/ForEach.hpp>

#include <Maths/Scalar.hpp>

/**
 * Private
 */

namespace
{

/** @brief Between the box and the window, then between the box and its text, in logical units. */
inline constexpr Lumen::Float32 Margin  = 8.0F;
inline constexpr Lumen::Float32 Padding = 6.0F;

/** @brief Opaque enough to read over any image, and the image still shows through. */
inline constexpr Lumen::Float32 BackgroundAlpha = 0.80F;

/* */

const Lumen::Maths::FColor &GetSeverityColor ( const Lumen::UI::FColorTheme &InTheme,
                                               const Lumen::DevConsole::EDebugDisplaySeverity InSeverity ) noexcept
{
    switch ( InSeverity )
    {
    case Lumen::DevConsole::EDebugDisplaySeverity::Warning:
        return InTheme.Warning;
    case Lumen::DevConsole::EDebugDisplaySeverity::Critical:
        return InTheme.Error;
    case Lumen::DevConsole::EDebugDisplaySeverity::Normal:
        break;
    }
    return InTheme.Text;
}

} // namespace

/**
 * Public
 */

Lumen::DevConsole::FDebugDisplayPainter::FDebugDisplayPainter ( const UI::FOverlayFont &InFont ) noexcept : Builder( InFont )
{
    /* */
}

/* */

const Lumen::UI::FRenderOverlayFrame &Lumen::DevConsole::FDebugDisplayPainter::Paint (
    const TSpan<const FDebugDisplayLine> InLines, const FRenderExtent3D &InExtent, const UI::FColorTheme &InTheme ) noexcept
{
    Builder.Reset();
    if ( InLines.empty() )
    {
        return Builder.GetFrame();
    }

    Float32 TextWidth = 0.0F;
    Algo::ForEach( InLines, [this, &TextWidth] ( const FDebugDisplayLine &InLine ) noexcept
    {
        TextWidth = Maths::Max( TextWidth, Builder.MeasureText( InLine.Text ) );
    } );

    const Float32 TextHeight = static_cast<Float32>( InLines.size() ) * Builder.GetLineHeight();
    const Float32 TextRight  = static_cast<Float32>( InExtent.Width ) - Margin - Padding;
    Builder.AddRect( { TextRight - TextWidth - Padding, Margin },
                     { TextWidth + ( 2.0F * Padding ), TextHeight + ( 2.0F * Padding ) },
                     InTheme.Background.WithAlpha( BackgroundAlpha ) );

    Float32 LineTop = Margin + Padding;
    Algo::ForEach( InLines, [&] ( const FDebugDisplayLine &InLine ) noexcept
    {
        Builder.AddText( { TextRight - Builder.MeasureText( InLine.Text ), LineTop }, InLine.Text,
                         GetSeverityColor( InTheme, InLine.Severity ) );
        LineTop += Builder.GetLineHeight();
    } );
    return Builder.GetFrame();
}

/* */

Lumen::UInt64 Lumen::DevConsole::FDebugDisplayPainter::GetFontGeneration () const noexcept
{
    return Builder.GetFontGeneration();
}

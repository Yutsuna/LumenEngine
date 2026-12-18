/**
 * @file ConsolePainter.cpp
 * @brief Console drawing.
 */

#include <View/ConsolePainter.hpp>

#include <Maths/Scalar.hpp>
#include <Maths/Vec.hpp>

#include <String/StringUtils.hpp>

#include <View/ConsoleTextLayout.hpp>

#include <cmath>
#include <format>

/**
 * Private
 */

namespace
{

using FColor = Lumen::Maths::FVec4f;
using FPoint = Lumen::Maths::FVec2f;

inline constexpr Lumen::Float32 CurtainShare    = 0.4F; /**< Of the height of the window. */
inline constexpr Lumen::Float32 Margin          = 8.0F;
inline constexpr Lumen::Float32 EdgeHeight      = 2.0F;
inline constexpr Lumen::Float32 CaretWidth      = 2.0F;
inline constexpr Lumen::Float32 BarWidth        = 4.0F;
inline constexpr Lumen::Float32 SeparatorHeight = 1.0F;
inline constexpr Lumen::Float32 SuggestionBar   = 2.0F;

/** @brief The most candidates the box of suggestions names; it counts the others. */
inline constexpr Lumen::USize MaxSuggestionRows = 12ULL;

/** @brief Horizontal strips of the vertical curtain gradient, and vertical strips of the accent edge. */
inline constexpr Lumen::USize CurtainBands = 64ULL;
inline constexpr Lumen::USize InputBands   = 32ULL;
inline constexpr Lumen::USize EdgeBands    = 64ULL;

/**
 * INFO: Catppuccin Mocha (https://catppuccin.com/palette/), straight RGBA in [0, 1].
 */
inline constexpr FColor MochaCrust    = { 0.0667F, 0.0667F, 0.1059F, 1.0F }; /**< #11111b */
inline constexpr FColor MochaMantle   = { 0.0941F, 0.0941F, 0.1451F, 1.0F }; /**< #181825 */
inline constexpr FColor MochaBase     = { 0.1176F, 0.1176F, 0.1804F, 1.0F }; /**< #1e1e2e */
inline constexpr FColor MochaSurface0 = { 0.1922F, 0.1961F, 0.2667F, 1.0F }; /**< #313244 */
inline constexpr FColor MochaSurface1 = { 0.2706F, 0.2784F, 0.3529F, 1.0F }; /**< #45475a */
inline constexpr FColor MochaSurface2 = { 0.3451F, 0.3569F, 0.4392F, 1.0F }; /**< #585b70 */
inline constexpr FColor MochaOverlay1 = { 0.4980F, 0.5176F, 0.6118F, 1.0F }; /**< #7f849c */
inline constexpr FColor MochaText     = { 0.8039F, 0.8392F, 0.9569F, 1.0F }; /**< #cdd6f4 */
inline constexpr FColor MochaMauve    = { 0.7961F, 0.6510F, 0.9686F, 1.0F }; /**< #cba6f7 */
inline constexpr FColor MochaBlue     = { 0.5373F, 0.7059F, 0.9804F, 1.0F }; /**< #89b4fa */
inline constexpr FColor MochaRed      = { 0.9529F, 0.5451F, 0.6588F, 1.0F }; /**< #f38ba8 */

/* */

/** @brief InColor with its alpha replaced: the overlay reads straight RGBA. */
constexpr FColor WithAlpha ( const FColor InColor, const Lumen::Float32 InAlpha ) noexcept
{
    return { InColor[0], InColor[1], InColor[2], InAlpha };
}

/* */

inline constexpr FColor CurtainTopColor    = WithAlpha( MochaBase, 0.94F );
inline constexpr FColor CurtainBottomColor = WithAlpha( MochaMantle, 0.96F );
inline constexpr FColor InputTopColor      = WithAlpha( MochaMantle, 0.96F );
inline constexpr FColor InputBottomColor   = WithAlpha( MochaCrust, 0.97F );
inline constexpr FColor SeparatorColor     = WithAlpha( MochaSurface1, 0.70F );
inline constexpr FColor SuggestionColor    = WithAlpha( MochaSurface0, 0.96F );
inline constexpr FColor ScrollBarColor     = WithAlpha( MochaSurface2, 0.90F );
inline constexpr FColor AccentColor        = MochaMauve;
inline constexpr FColor AccentEndColor     = MochaBlue;
inline constexpr FColor TextColor          = MochaText;
inline constexpr FColor MutedColor         = MochaOverlay1;
inline constexpr FColor ErrorColor         = MochaRed;

/* */

/** @brief The color at InT, from zero (InFrom) to one (InTo). */
constexpr FColor MixColor ( const FColor &InFrom, const FColor &InTo, const Lumen::Float32 InT ) noexcept
{
    return InFrom + ( InTo - InFrom ) * InT;
}

/* */

/** @brief A vertical gradient from InTop to InBottom, sliced into horizontal strips colored at their middle. */
void PaintVerticalGradient ( Lumen::UI::FOverlayBuilder &InOutBuilder,
                             const FPoint &InPosition,
                             const FPoint &InSize,
                             const FColor &InTop,
                             const FColor &InBottom,
                             const Lumen::USize InBands ) noexcept
{
    for ( Lumen::USize Band = 0ULL; Band < InBands; ++Band )
    {
        const Lumen::Float32 Start = static_cast<Lumen::Float32>( Band ) / static_cast<Lumen::Float32>( InBands );
        const Lumen::Float32 End   = static_cast<Lumen::Float32>( Band + 1ULL ) / static_cast<Lumen::Float32>( InBands );
        InOutBuilder.AddRect( { InPosition.X, InPosition.Y + InSize.Y * Start }, { InSize.X, InSize.Y * ( End - Start ) },
                              MixColor( InTop, InBottom, ( Start + End ) * 0.5F ) );
    }
}

/* */

/** @brief A horizontal gradient from InLeft to InRight, sliced into vertical strips colored at their middle. */
void PaintHorizontalGradient ( Lumen::UI::FOverlayBuilder &InOutBuilder,
                               const FPoint &InPosition,
                               const FPoint &InSize,
                               const FColor &InLeft,
                               const FColor &InRight,
                               const Lumen::USize InBands ) noexcept
{
    for ( Lumen::USize Band = 0ULL; Band < InBands; ++Band )
    {
        const Lumen::Float32 Start = static_cast<Lumen::Float32>( Band ) / static_cast<Lumen::Float32>( InBands );
        const Lumen::Float32 End   = static_cast<Lumen::Float32>( Band + 1ULL ) / static_cast<Lumen::Float32>( InBands );
        InOutBuilder.AddRect( { InPosition.X + InSize.X * Start, InPosition.Y }, { InSize.X * ( End - Start ), InSize.Y },
                              MixColor( InLeft, InRight, ( Start + End ) * 0.5F ) );
    }
}

/* */

FColor GetLineColor ( const Lumen::EConsoleLineKind InKind ) noexcept
{
    switch ( InKind )
    {
    case Lumen::EConsoleLineKind::Input:
        return AccentColor;
    case Lumen::EConsoleLineKind::Result:
        return TextColor;
    case Lumen::EConsoleLineKind::Error:
        return ErrorColor;
    case Lumen::EConsoleLineKind::Log:
        break;
    }
    return MutedColor;
}

/* */

/** @brief The whole cells of InCellSize that InSize holds, never less than InLeast. */
Lumen::USize CountCells ( const Lumen::Float32 InSize, const Lumen::Float32 InCellSize, const Lumen::USize InLeast ) noexcept
{
    const Lumen::Float32 Cells = std::floor( InSize / InCellSize );
    return Cells > static_cast<Lumen::Float32>( InLeast ) ? static_cast<Lumen::USize>( Cells ) : InLeast;
}

} // namespace

/**
 * Public
 */

Lumen::DevConsole::FConsolePainter::FConsolePainter ( TSharedPtr<const UI::FFontAtlas> InFont ) noexcept
    : Font( std::move( InFont ) ), Builder( *Font )
{
    /* */
}

/* */

const Lumen::UI::FRenderOverlayFrame &Lumen::DevConsole::FConsolePainter::Paint ( const FConsoleScene &InScene,
                                                                                  FConsoleScrollback &InOutScrollback ) noexcept
{
    const Float32 LineHeight = Font->GetLineHeight();
    const Float32 Width      = static_cast<Float32>( InScene.Extent.Width );

    /**
     * INFO: The curtain is a whole number of rows tall, so that the output neither clips its top row nor leaves a gap.
     */
    const Float32 Room       = ( static_cast<Float32>( InScene.Extent.Height ) * CurtainShare ) - ( 2.0F * Margin );
    const USize TotalRows    = CountCells( Room, LineHeight, 2ULL );
    const USize Columns      = CountCells( Width - ( 2.0F * Margin ) - BarWidth, Font->GetAdvance(), 1ULL );
    const FInputRows Input   = LayOutInput( InScene, Columns, TotalRows / 2ULL );
    const USize OutputRows   = TotalRows - Input.ShownRows;
    const Float32 InputRoom  = ( static_cast<Float32>( Input.ShownRows ) * LineHeight ) + Margin;
    const Float32 OutputRoom = ( static_cast<Float32>( OutputRows ) * LineHeight ) + Margin;
    const Float32 Top        = ( InScene.Opening - 1.0F ) * ( OutputRoom + InputRoom + EdgeHeight );

    InOutScrollback.Resize( Columns, OutputRows );

    Builder.Reset();
    PaintVerticalGradient( Builder, { 0.0F, Top }, { Width, OutputRoom }, CurtainTopColor, CurtainBottomColor, CurtainBands );
    PaintOutput( InOutScrollback, InScene.Extent, Top + OutputRoom );
    PaintScrollBar( InOutScrollback, Width, Top, Top + OutputRoom );
    Builder.AddRect( { 0.0F, Top + OutputRoom - SeparatorHeight }, { Width, SeparatorHeight }, SeparatorColor );

    PaintVerticalGradient( Builder, { 0.0F, Top + OutputRoom }, { Width, InputRoom }, InputTopColor, InputBottomColor,
                           InputBands );
    PaintInput( InScene, Input, Top + OutputRoom + ( Margin * 0.5F ) );

    const Float32 Edge = Top + OutputRoom + InputRoom;
    PaintHorizontalGradient( Builder, { 0.0F, Edge }, { Width, EdgeHeight }, AccentColor, AccentEndColor, EdgeBands );
    PaintSuggestions( InScene, Edge + EdgeHeight );
    return Builder.GetFrame();
}

/**
 * Private
 */

Lumen::DevConsole::FConsolePainter::FInputRows Lumen::DevConsole::FConsolePainter::LayOutInput ( const FConsoleScene &InScene,
                                                                                                 const USize InColumns,
                                                                                                 const USize InMaxRows ) noexcept
{
    /** NOTE: Beside the text stand the prompt, the space after it, and the cell the caret needs past a full row. */
    const USize Taken = CountColumns( InScene.Prompt ) + 2ULL;

    FInputRows Input;
    Input.Rows = WrapText( InScene.Input, InColumns > Taken ? InColumns - Taken : 1ULL );

    /**
     * INFO: The caret is on the last row starting at or before it: past a wrapped row, it shows at the start of the next.
     */
    for ( USize Row = 0ULL; Row < Input.Rows.size(); ++Row )
    {
        const USize RowOffset = static_cast<USize>( Input.Rows[Row].data() - InScene.Input.data() );
        if ( RowOffset > InScene.CaretOffset )
        {
            break;
        }
        Input.CaretRow    = Row;
        Input.CaretColumn = CountColumns( InScene.Input.substr( RowOffset, InScene.CaretOffset - RowOffset ) );
    }

    Input.ShownRows = Maths::Min( Input.Rows.size(), InMaxRows );
    Input.FirstRow  = Input.CaretRow >= Input.ShownRows ? Input.CaretRow + 1ULL - Input.ShownRows : 0ULL;
    return Input;
}

/* */

void Lumen::DevConsole::FConsolePainter::PaintOutput ( const FConsoleScrollback &InScrollback,
                                                       const FRenderExtent3D &InExtent,
                                                       const Float32 InBottom ) noexcept
{
    /** NOTE: Cut at the bottom of the output: a glyph may hang below its cell. */
    Builder.PushScissor(
        FRenderRect2D{ .X = 0, .Y = 0, .Width = InExtent.Width, .Height = static_cast<UInt32>( Maths::Max( InBottom, 0.0F ) ) } );
    Float32 LineTop = InBottom;
    for ( const FConsoleRow &Row : InScrollback.GetVisibleRows() )
    {
        LineTop -= Font->GetLineHeight();
        Builder.AddText( { Margin, LineTop }, Row.Text, GetLineColor( Row.Kind ) );
    }
    Builder.PopScissor();
}

/* */

void Lumen::DevConsole::FConsolePainter::PaintScrollBar ( const FConsoleScrollback &InScrollback,
                                                          const Float32 InRight,
                                                          const Float32 InTop,
                                                          const Float32 InBottom ) noexcept
{
    const Float32 AllRows   = static_cast<Float32>( InScrollback.GetRowCount() );
    const Float32 Track     = InBottom - InTop;
    const Float32 ShownRows = ( Track - Margin ) / Font->GetLineHeight();
    if ( ShownRows >= AllRows )
    {
        return;
    }
    const Float32 Height = Track * ShownRows / AllRows;
    const Float32 Below  = Track * static_cast<Float32>( InScrollback.GetScroll() ) / AllRows;
    Builder.AddRect( { InRight - BarWidth, InBottom - Below - Height }, { BarWidth, Height }, ScrollBarColor );
}

/* */

void Lumen::DevConsole::FConsolePainter::PaintInput ( const FConsoleScene &InScene,
                                                      const FInputRows &InRows,
                                                      const Float32 InTop ) noexcept
{
    const Float32 LineHeight = Font->GetLineHeight();
    const Float32 TextLeft   = Margin + Builder.MeasureText( InScene.Prompt ) + Font->GetAdvance();

    Builder.AddText( { Margin, InTop }, InScene.Prompt, AccentColor );
    for ( USize Shown = 0ULL; Shown < InRows.ShownRows; ++Shown )
    {
        Builder.AddText( { TextLeft, InTop + ( static_cast<Float32>( Shown ) * LineHeight ) },
                         InRows.Rows[InRows.FirstRow + Shown], TextColor );
    }
    if ( InScene.bCaretVisible )
    {
        Builder.AddRect( { TextLeft + ( static_cast<Float32>( InRows.CaretColumn ) * Font->GetAdvance() ),
                           InTop + ( static_cast<Float32>( InRows.CaretRow - InRows.FirstRow ) * LineHeight ) },
                         { CaretWidth, LineHeight }, AccentColor );
    }
}

/* */

void Lumen::DevConsole::FConsolePainter::PaintSuggestions ( const FConsoleScene &InScene, const Float32 InTop ) noexcept
{
    if ( InScene.Suggestions.empty() )
    {
        return;
    }

    const TSpan<const FString> Named = InScene.Suggestions.first( Maths::Min( InScene.Suggestions.size(), MaxSuggestionRows ) );
    FString Text                     = JoinStrings( Named, "\n" );
    USize RowCount                   = Named.size();
    if ( Named.size() < InScene.Suggestions.size() )
    {
        AppendLine( Text, std::format( "... and {} more", InScene.Suggestions.size() - Named.size() ) );
        ++RowCount;
    }

    const Float32 BoxHeight = ( static_cast<Float32>( RowCount ) * Font->GetLineHeight() ) + Margin;
    Builder.AddRect( { 0.0F, InTop }, { Builder.MeasureText( Text ) + ( 2.0F * Margin ), BoxHeight }, SuggestionColor );
    Builder.AddRect( { 0.0F, InTop }, { SuggestionBar, BoxHeight }, AccentColor );
    Builder.AddText( { Margin, InTop + ( Margin * 0.5F ) }, Text, TextColor );
}

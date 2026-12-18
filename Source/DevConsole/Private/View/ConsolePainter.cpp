/**
 * @file ConsolePainter.cpp
 * @brief Console drawing.
 */

#include <View/ConsolePainter.hpp>

#include <Maths/Scalar.hpp>

#include <String/StringUtils.hpp>

#include <View/ConsoleTextLayout.hpp>

#include <cmath>
#include <format>

/**
 * Private
 */

namespace
{

/* */

inline Lumen::Maths::FColor GetLineColor ( const Lumen::DevConsole::FConsoleTheme &InTheme,
                                           const Lumen::EConsoleLineKind InKind ) noexcept
{
    switch ( InKind )
    {
    case Lumen::EConsoleLineKind::Input:
        return InTheme.Accent;
    case Lumen::EConsoleLineKind::Result:
        return InTheme.Text;
    case Lumen::EConsoleLineKind::Error:
        return InTheme.Error;
    case Lumen::EConsoleLineKind::Log:
        break;
    }
    return InTheme.Muted;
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

Lumen::DevConsole::FConsolePainter::FConsolePainter ( TSharedPtr<const UI::FFontAtlas> InFont, FConsoleStyle InStyle ) noexcept
    : Font( std::move( InFont ) ), Style( InStyle ), Builder( *Font )
{
    /* */
}

/* */

const Lumen::UI::FRenderOverlayFrame &Lumen::DevConsole::FConsolePainter::Paint ( const FConsoleScene &InScene,
                                                                                  FConsoleScrollback &InOutScrollback ) noexcept
{
    const Float32 LineHeight = Font->GetLineHeight();
    const Float32 Width      = static_cast<Float32>( InScene.Extent.Width );
    const Float32 Margin     = Style.Metrics.Margin;

    /**
     * INFO: The curtain is a whole number of rows tall, so that the output neither clips its top row nor leaves a gap.
     */
    const Float32 Room       = ( static_cast<Float32>( InScene.Extent.Height ) * Style.Metrics.CurtainShare ) - ( 2.0F * Margin );
    const USize TotalRows    = CountCells( Room, LineHeight, 2ULL );
    const USize Columns      = CountCells( Width - ( 2.0F * Margin ) - Style.Metrics.BarWidth, Font->GetAdvance(), 1ULL );
    const FInputRows Input   = LayOutInput( InScene, Columns, TotalRows / 2ULL );
    const USize OutputRows   = TotalRows - Input.ShownRows;
    const Float32 InputRoom  = ( static_cast<Float32>( Input.ShownRows ) * LineHeight ) + Margin;
    const Float32 OutputRoom = ( static_cast<Float32>( OutputRows ) * LineHeight ) + Margin;
    const Float32 Top        = ( InScene.Opening - 1.0F ) * ( OutputRoom + InputRoom + Style.Metrics.EdgeHeight );

    InOutScrollback.Resize( Columns, OutputRows );

    /**
     * INFO: Reset the frame, then paint the output curtain, its contents, scrollbar, and separator.
     */

    Builder.Reset();
    Builder.AddVerticalGradient( { 0.0F, Top }, { Width, OutputRoom }, Style.Theme.CurtainTop, Style.Theme.CurtainBottom );
    PaintOutput( InOutScrollback, InScene.Extent, Top + OutputRoom );
    PaintScrollBar( InOutScrollback, Width, Top, Top + OutputRoom );
    Builder.AddRect( { 0.0F, Top + OutputRoom - Style.Metrics.SeparatorHeight }, { Width, Style.Metrics.SeparatorHeight },
                     Style.Theme.Separator );

    /**
     * INFO: Paint the input curtain, its contents, and the edge gradient.
     */

    Builder.AddVerticalGradient( { 0.0F, Top + OutputRoom }, { Width, InputRoom }, Style.Theme.InputTop,
                                 Style.Theme.InputBottom );
    PaintInput( InScene, Input, Top + OutputRoom + ( Margin * 0.5F ) );

    /**
     * INFO: Paint the edge gradient.
     */

    const Float32 Edge = Top + OutputRoom + InputRoom;
    Builder.AddHorizontalGradient( { 0.0F, Edge }, { Width, Style.Metrics.EdgeHeight }, Style.Theme.Accent,
                                   Style.Theme.AccentEnd );

    /**
     * INFO: Paint the suggestions.
     */

    PaintSuggestions( InScene, Edge + Style.Metrics.EdgeHeight );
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
    /**
     * NOTE: Cut at the bottom of the output: a glyph may hang below its cell.
     */
    FRenderRect2D Rec2d = {
        .X = 0, .Y = 0, .Width = InExtent.Width, .Height = static_cast<UInt32>( Maths::Max( InBottom, 0.0F ) ) };
    Builder.PushScissor( Rec2d );

    Float32 LineTop = InBottom;

    Algo::ForEach( InScrollback.GetVisibleRows(), [&] ( const FConsoleRow &Row )
    {
        LineTop -= Font->GetLineHeight();
        Builder.AddText( { Style.Metrics.Margin, LineTop }, Row.Text, GetLineColor( Style.Theme, Row.Kind ) );
    } );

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
    const Float32 ShownRows = ( Track - Style.Metrics.Margin ) / Font->GetLineHeight();
    if ( ShownRows >= AllRows )
    {
        return;
    }
    const Float32 Height = Track * ShownRows / AllRows;
    const Float32 Below  = Track * static_cast<Float32>( InScrollback.GetScroll() ) / AllRows;

    const Maths::FVec2f Position = { InRight - Style.Metrics.BarWidth, InBottom - Below - Height };
    const Maths::FVec2f Size     = { Style.Metrics.BarWidth, Height };
    Builder.AddRect( Position, Size, Style.Theme.ScrollBar );
}

/* */

void Lumen::DevConsole::FConsolePainter::PaintInput ( const FConsoleScene &InScene,
                                                      const FInputRows &InRows,
                                                      const Float32 InTop ) noexcept
{
    const Float32 LineHeight = Font->GetLineHeight();
    const Float32 TextLeft   = Style.Metrics.Margin + Builder.MeasureText( InScene.Prompt ) + Font->GetAdvance();

    Builder.AddText( { Style.Metrics.Margin, InTop }, InScene.Prompt, Style.Theme.Accent );
    for ( USize Shown = 0ULL; Shown < InRows.ShownRows; ++Shown )
    {
        const Maths::FVec2f Position = { TextLeft, InTop + ( static_cast<Float32>( Shown ) * LineHeight ) };
        const FStringView Text       = InRows.Rows[InRows.FirstRow + Shown];
        Builder.AddText( Position, Text, Style.Theme.Text );
    }
    if ( InScene.bCaretVisible )
    {
        Builder.AddRect( { TextLeft + ( static_cast<Float32>( InRows.CaretColumn ) * Font->GetAdvance() ),
                           InTop + ( static_cast<Float32>( InRows.CaretRow - InRows.FirstRow ) * LineHeight ) },
                         { Style.Metrics.CaretWidth, LineHeight }, Style.Theme.Accent );
    }
}

/* */

void Lumen::DevConsole::FConsolePainter::PaintSuggestions ( const FConsoleScene &InScene, const Float32 InTop ) noexcept
{
    if ( InScene.Suggestions.empty() )
    {
        return;
    }

    const TSpan<const FString> Named =
        InScene.Suggestions.first( Maths::Min( InScene.Suggestions.size(), Style.Metrics.MaxSuggestionRows ) );
    FString Text   = JoinStrings( Named, "\n" );
    USize RowCount = Named.size();
    if ( Named.size() < InScene.Suggestions.size() )
    {
        AppendLine( Text, std::format( "... and {} more", InScene.Suggestions.size() - Named.size() ) );
        ++RowCount;
    }

    const Float32 BoxHeight = ( static_cast<Float32>( RowCount ) * Font->GetLineHeight() ) + Style.Metrics.Margin;

    const Maths::FVec2f Position     = { 0.0F, InTop };
    const Maths::FVec2f Size         = { Builder.MeasureText( Text ) + ( 2.0F * Style.Metrics.Margin ), BoxHeight };
    const Maths::FVec2f BarSize      = { Style.Metrics.SuggestionBar, BoxHeight };
    const Maths::FVec2f TextPosition = { Style.Metrics.Margin, InTop + ( Style.Metrics.Margin * 0.5F ) };

    Builder.AddRect( Position, Size, Style.Theme.Suggestion );
    Builder.AddRect( Position, BarSize, Style.Theme.Accent );
    Builder.AddText( TextPosition, Text, Style.Theme.Text );
}

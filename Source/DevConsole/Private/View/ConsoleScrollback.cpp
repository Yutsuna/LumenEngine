/**
 * @file ConsoleScrollback.cpp
 * @brief Console output storage and scrolling.
 */

#include <View/ConsoleScrollback.hpp>

#include <Algo/ForEach.hpp>

#include <Maths/Scalar.hpp>

#include <String/StringUtils.hpp>

#include <View/ConsoleTextLayout.hpp>

/**
 * Public
 */

Lumen::DevConsole::FConsoleScrollback::FConsoleScrollback ( const USize InCapacity ) noexcept
    : Capacity( Maths::Max<USize>( InCapacity, 1ULL ) )
{
    /* */
}

/* */

void Lumen::DevConsole::FConsoleScrollback::Add ( FConsoleOutputLine InLine ) noexcept
{
    InLine.Text         = ReplaceAll( InLine.Text, "\t", "    " );
    const USize Width   = CountColumns( InLine.Text );
    FEntry Entry        = { .Line = std::move( InLine ), .Columns = Width };
    const USize NewRows = CountRows( Entry );

    if ( Entries.size() < Capacity )
    {
        Entries.push_back( std::move( Entry ) );
    }
    else
    {
        RowCount -= CountRows( Entries[Oldest] );
        Entries[Oldest] = std::move( Entry );
        Oldest          = ( Oldest + 1ULL ) % Capacity;
    }
    RowCount += NewRows;
    if ( RowOffset > 0ULL )
    {
        RowOffset += NewRows;
    }
    ClampScroll();
}

/* */

void Lumen::DevConsole::FConsoleScrollback::Clear () noexcept
{
    Entries.clear();
    Oldest    = 0ULL;
    RowCount  = 0ULL;
    RowOffset = 0ULL;
}

/* */

void Lumen::DevConsole::FConsoleScrollback::Resize ( const USize InColumns, const USize InRows ) noexcept
{
    const USize NewColumns = Maths::Max<USize>( InColumns, 1ULL );
    Rows                   = Maths::Max<USize>( InRows, 1ULL );
    if ( NewColumns != Columns )
    {
        Columns  = NewColumns;
        RowCount = 0ULL;
        Algo::ForEach( Entries, [this] ( const FEntry &InEntry ) noexcept
        {
            RowCount += CountRows( InEntry );
        } );
    }
    ClampScroll();
}

/* */

void Lumen::DevConsole::FConsoleScrollback::Scroll ( const ISize InRows ) noexcept
{
    RowOffset = static_cast<USize>( Maths::Max<ISize>( static_cast<ISize>( RowOffset ) + InRows, 0 ) );
    ClampScroll();
}

/* */

void Lumen::DevConsole::FConsoleScrollback::ScrollPages ( const ISize InPages ) noexcept
{
    Scroll( InPages * Maths::Max<ISize>( static_cast<ISize>( Rows ) - 1, 1 ) );
}

/* */

void Lumen::DevConsole::FConsoleScrollback::ScrollToLatest () noexcept
{
    RowOffset = 0ULL;
}

/* */

Lumen::TVector<Lumen::DevConsole::FConsoleRow> Lumen::DevConsole::FConsoleScrollback::GetVisibleRows () const noexcept
{
    TVector<FConsoleRow> Visible;
    Visible.reserve( Rows );
    USize Hidden = RowOffset;
    for ( USize Age = 0ULL; Age < Entries.size() and Visible.size() < Rows; ++Age )
    {
        const FEntry &Entry = GetEntry( Age );
        if ( const USize EntryRows = CountRows( Entry ); Hidden >= EntryRows )
        {
            Hidden -= EntryRows;
            continue;
        }

        const TVector<FStringView> Pieces = WrapText( Entry.Line.Text, Columns );
        for ( USize Remaining = Pieces.size() - Hidden; Remaining > 0ULL and Visible.size() < Rows; --Remaining )
        {
            Visible.push_back( FConsoleRow{ .Text = Pieces[Remaining - 1ULL], .Kind = Entry.Line.Kind } );
        }
        Hidden = 0ULL;
    }
    return Visible;
}

/* */

Lumen::USize Lumen::DevConsole::FConsoleScrollback::GetRowCount () const noexcept
{
    return RowCount;
}

/* */

Lumen::USize Lumen::DevConsole::FConsoleScrollback::GetScroll () const noexcept
{
    return RowOffset;
}

/**
 * Private
 */

const Lumen::DevConsole::FConsoleScrollback::FEntry &
Lumen::DevConsole::FConsoleScrollback::GetEntry ( const USize InAge ) const noexcept
{
    return Entries[( Oldest + Entries.size() - 1ULL - InAge ) % Entries.size()];
}

/* */

Lumen::USize Lumen::DevConsole::FConsoleScrollback::CountRows ( const FEntry &InEntry ) const noexcept
{
    return CountWrappedRows( InEntry.Columns, Columns );
}

/* */

void Lumen::DevConsole::FConsoleScrollback::ClampScroll () noexcept
{
    RowOffset = Maths::Min<USize>( RowOffset, RowCount > Rows ? RowCount - Rows : 0ULL );
}

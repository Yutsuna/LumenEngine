/**
 * @file ConsoleScrollbackTests.cpp
 * @brief Capacity, wrapping and scrolling of the console output.
 */

#include <View/ConsoleScrollback.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    void AddLines ( DevConsole::FConsoleScrollback &InOutScrollback, const std::initializer_list<FStringView> InLines )
    {
        for ( const FStringView Line : InLines )
        {
            InOutScrollback.Add( FConsoleOutputLine{ .Kind = EConsoleLineKind::Result, .Text = FString( Line ) } );
        }
    }

    /** @brief The visible rows from top to bottom, as one text. */
    [[nodiscard]] FString Show ( const DevConsole::FConsoleScrollback &InScrollback )
    {
        FString Text;
        for ( const DevConsole::FConsoleRow &Row : InScrollback.GetVisibleRows() )
        {
            Text = FString( Row.Text ) + ( Text.empty() ? "" : "|" ) + Text;
        }
        return Text;
    }

} // namespace

LUMEN_TEST( FConsoleScrollback_Lines, KeepsTheLatestUpToItsCapacity )
{
    DevConsole::FConsoleScrollback Scrollback( 3ULL );
    Scrollback.Resize( 10ULL, 5ULL );
    AddLines( Scrollback, { "a", "b", "c", "d", "e" } );
    LUMEN_CHECK_EQ( Show( Scrollback ), "c|d|e" );
    LUMEN_CHECK_EQ( Scrollback.GetRowCount(), 3ULL );

    Scrollback.Clear();
    LUMEN_CHECK_TRUE( Scrollback.GetVisibleRows().empty() );
    AddLines( Scrollback, { "f" } );
    LUMEN_CHECK_EQ( Show( Scrollback ), "f" );
}

LUMEN_TEST( FConsoleScrollback_Lines, WrapsToTheWidthAndCountsAgainWhenItChanges )
{
    DevConsole::FConsoleScrollback Scrollback( 8ULL );
    Scrollback.Resize( 2ULL, 2ULL );
    AddLines( Scrollback, { "abcde", "\tx" } );
    LUMEN_CHECK_EQ( Scrollback.GetRowCount(), 6ULL );
    LUMEN_CHECK_EQ( Show( Scrollback ), "  |x" );

    Scrollback.Resize( 8ULL, 2ULL );
    LUMEN_CHECK_EQ( Scrollback.GetRowCount(), 2ULL );
    LUMEN_CHECK_EQ( Show( Scrollback ), "abcde|    x" );
}

LUMEN_TEST( FConsoleScrollback_Scroll, StopsAtBothEndsAndCutsThroughAWrappedLine )
{
    DevConsole::FConsoleScrollback Scrollback( 8ULL );
    Scrollback.Resize( 2ULL, 2ULL );
    AddLines( Scrollback, { "a", "bbcc", "d" } );
    Scrollback.Scroll( 1 );
    LUMEN_CHECK_EQ( Show( Scrollback ), "bb|cc" );
    Scrollback.Scroll( 100 );
    LUMEN_CHECK_EQ( Scrollback.GetScroll(), 2ULL );
    LUMEN_CHECK_EQ( Show( Scrollback ), "a|bb" );
    Scrollback.ScrollPages( -1 );
    LUMEN_CHECK_EQ( Show( Scrollback ), "bb|cc" );
    Scrollback.Scroll( -100 );
    LUMEN_CHECK_EQ( Show( Scrollback ), "cc|d" );
}

LUMEN_TEST( FConsoleScrollback_Scroll, KeepsItsPlaceWhileLinesArrive )
{
    DevConsole::FConsoleScrollback Scrollback( 16ULL );
    Scrollback.Resize( 4ULL, 2ULL );
    AddLines( Scrollback, { "a", "b", "c", "d" } );
    Scrollback.Scroll( 1 );
    AddLines( Scrollback, { "e", "f" } );
    LUMEN_CHECK_EQ( Show( Scrollback ), "b|c" );
    Scrollback.ScrollToLatest();
    LUMEN_CHECK_EQ( Show( Scrollback ), "e|f" );
}

} // namespace Lumen

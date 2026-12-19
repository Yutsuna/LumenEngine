/**
 * @file ConsoleHistoryBrowserTests.cpp
 * @brief Walking the console history from a draft and back to it.
 */

#include <View/ConsoleHistoryBrowser.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

LUMEN_TEST( FConsoleHistoryBrowser_Walk, GoesToTheOldestAndBackToTheDraft )
{
    DevConsole::FConsoleHistoryBrowser History;
    LUMEN_CHECK_FALSE( History.IsBrowsing() );

    History.Begin( { "first", "second" }, "draft" );
    LUMEN_CHECK_TRUE( History.IsBrowsing() );
    LUMEN_CHECK_EQ( History.GoBack().ValueOr( "" ), "second" );
    LUMEN_CHECK_EQ( History.GoBack().ValueOr( "" ), "first" );
    LUMEN_CHECK_FALSE( History.GoBack().HasValue() );
    LUMEN_CHECK_EQ( History.GoForward().ValueOr( "" ), "second" );
    LUMEN_CHECK_EQ( History.GoForward().ValueOr( "" ), "draft" );
    LUMEN_CHECK_FALSE( History.GoForward().HasValue() );

    History.End();
    LUMEN_CHECK_FALSE( History.IsBrowsing() );
    LUMEN_CHECK_FALSE( History.GoBack().HasValue() );
    LUMEN_CHECK_FALSE( History.GoForward().HasValue() );
}

} // namespace Lumen

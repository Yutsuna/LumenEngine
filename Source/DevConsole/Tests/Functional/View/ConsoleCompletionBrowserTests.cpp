/**
 * @file ConsoleCompletionBrowserTests.cpp
 * @brief Cycling the candidates of a completion.
 */

#include <View/ConsoleCompletionBrowser.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

LUMEN_TEST( FConsoleCompletionBrowser_Cycle, StepsForwardBackwardAndWraps )
{
    DevConsole::FConsoleCompletionBrowser Completion;
    LUMEN_CHECK_FALSE( Completion.IsCycling() );
    LUMEN_CHECK_FALSE( Completion.Step( false ).HasValue() );

    Completion.Begin( { "Lumen.A", "Lumen.B", "Lumen.C" } );
    LUMEN_CHECK_TRUE( Completion.IsCycling() );
    LUMEN_CHECK_EQ( Completion.GetSelection(), 3ULL );
    LUMEN_CHECK_EQ( Completion.Step( false ).ValueOr( "" ), "Lumen.A" );
    LUMEN_CHECK_EQ( Completion.GetSelection(), 0ULL );
    LUMEN_CHECK_EQ( Completion.Step( false ).ValueOr( "" ), "Lumen.B" );
    LUMEN_CHECK_EQ( Completion.Step( true ).ValueOr( "" ), "Lumen.A" );
    LUMEN_CHECK_EQ( Completion.Step( true ).ValueOr( "" ), "Lumen.C" );
    LUMEN_CHECK_EQ( Completion.Step( false ).ValueOr( "" ), "Lumen.A" );

    Completion.End();
    LUMEN_CHECK_FALSE( Completion.IsCycling() );
    LUMEN_CHECK_FALSE( Completion.Step( false ).HasValue() );
}

/* */

LUMEN_TEST( FConsoleCompletionBrowser_Cycle, BackwardFromTheStartLandsOnTheLastCandidate )
{
    DevConsole::FConsoleCompletionBrowser Completion;
    Completion.Begin( { "a", "b" } );
    LUMEN_CHECK_EQ( Completion.Step( true ).ValueOr( "" ), "b" );
    LUMEN_CHECK_EQ( Completion.Step( false ).ValueOr( "" ), "a" );
}

} // namespace Lumen

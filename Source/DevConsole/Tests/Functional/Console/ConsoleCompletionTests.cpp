/**
 * @file ConsoleCompletionTests.cpp
 * @brief Functional tests for console prefix completion.
 */

#include <Console/ConsoleCompletion.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    inline TVector<FString> Names () noexcept
    {
        return { "set", "Renderer.Technique", "renderer.PathTracing.Bounces", "Renderer.Technique", "get", "Console.Execute" };
    }

    /* */

    LUMEN_TEST( FConsoleCompletion_Prefix, MatchesIgnoringCaseAndSorts )
    {
        const TVector<FString> Candidates = Names();
        const TVector<FString> Matches    = DevConsole::CompleteConsolePrefix( Candidates, "RENDERER." );
        LUMEN_CHECK_EQ( Matches.size(), 2ULL );
        LUMEN_CHECK_EQ( Matches[0], "renderer.PathTracing.Bounces" );
        LUMEN_CHECK_EQ( Matches[1], "Renderer.Technique" );
    }

    /* */

    LUMEN_TEST( FConsoleCompletion_Prefix, DropsDuplicatesOfAnyCasing )
    {
        const TVector<FString> Candidates = { "Help", "help", "HELP", "history" };
        const TVector<FString> Matches    = DevConsole::CompleteConsolePrefix( Candidates, "h" );
        LUMEN_CHECK_EQ( Matches.size(), 2ULL );
        LUMEN_CHECK_EQ( Matches[0], "Help" );
        LUMEN_CHECK_EQ( Matches[1], "history" );
    }

    /* */

    LUMEN_TEST( FConsoleCompletion_Prefix, EmptyPrefixSelectsEverythingAndNoMatchSelectsNothing )
    {
        const TVector<FString> Candidates = Names();
        LUMEN_CHECK_EQ( DevConsole::CompleteConsolePrefix( Candidates, {} ).size(), 5ULL );
        LUMEN_CHECK_TRUE( DevConsole::CompleteConsolePrefix( Candidates, "zzz" ).empty() );
        LUMEN_CHECK_TRUE( DevConsole::CompleteConsolePrefix( {}, "g" ).empty() );
    }

    /* */

    LUMEN_TEST( FConsoleCompletion_Prefix, ExactNameMatchesItself )
    {
        const TVector<FString> Candidates = Names();
        const TVector<FString> Matches    = DevConsole::CompleteConsolePrefix( Candidates, "get" );
        LUMEN_CHECK_EQ( Matches.size(), 1ULL );
        LUMEN_CHECK_EQ( Matches[0], "get" );
    }

    /* */

    LUMEN_TEST( FConsoleCompletion_CommonPrefix, IsTheLongestSharedTextInTheSpellingOfTheFirst )
    {
        const TVector<FString> Candidates = { "get Renderer.Technique", "get renderer.TargetSamples" };
        LUMEN_CHECK_EQ( DevConsole::FindCommonPrefix( Candidates ), "get Renderer.T" );
        LUMEN_CHECK_EQ( DevConsole::FindCommonPrefix( TVector<FString>{ "help" } ), "help" );
        LUMEN_CHECK_EQ( DevConsole::FindCommonPrefix( TVector<FString>{ "help", "list" } ), "" );
        LUMEN_CHECK_EQ( DevConsole::FindCommonPrefix( {} ), "" );
    }

    /* */

    LUMEN_TEST( FConsoleCompletion_CommonPrefix, NeverEndsInsideACodePoint )
    {
        /**
         * NOTE: é and è share their first byte.
         */
        LUMEN_CHECK_EQ( DevConsole::FindCommonPrefix( TVector<FString>{ "caf\xC3\xA9", "caf\xC3\xA8" } ), "caf" );
    }

} // namespace

} // namespace Lumen

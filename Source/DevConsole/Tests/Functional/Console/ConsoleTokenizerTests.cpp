/**
 * @file ConsoleTokenizerTests.cpp
 * @brief Functional tests for the console line tokenizer.
 */

#include <Console/ConsoleTokenizer.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    [[nodiscard]] TVector<DevConsole::FConsoleStatement> Tokenize ( const FStringView InLine )
    {
        auto Statements = DevConsole::TokenizeConsoleLine( InLine );
        LUMEN_CHECK_HAS_VALUE( Statements );
        return Statements ? std::move( *Statements ) : TVector<DevConsole::FConsoleStatement>{};
    }

} // namespace

LUMEN_TEST( FConsoleTokenizer_Words, SplitOnWhitespace )
{
    const auto Statements = Tokenize( "  set   Renderer.Technique\tRaster  " );
    LUMEN_CHECK_EQ( Statements.size(), 1ULL );
    LUMEN_CHECK_EQ( Statements[0].size(), 3ULL );
    LUMEN_CHECK_EQ( Statements[0][0], "set" );
    LUMEN_CHECK_EQ( Statements[0][1], "Renderer.Technique" );
    LUMEN_CHECK_EQ( Statements[0][2], "Raster" );
}

LUMEN_TEST( FConsoleTokenizer_Words, EmptyLineHasNoStatement )
{
    LUMEN_CHECK_TRUE( Tokenize( "" ).empty() );
    LUMEN_CHECK_TRUE( Tokenize( "   \t " ).empty() );
}

LUMEN_TEST( FConsoleTokenizer_Statements, SemicolonsSeparateAndEmptyOnesDrop )
{
    const auto Statements = Tokenize( "a 1 ;; b ; ; c" );
    LUMEN_CHECK_EQ( Statements.size(), 3ULL );
    LUMEN_CHECK_EQ( Statements[0].size(), 2ULL );
    LUMEN_CHECK_EQ( Statements[1].size(), 1ULL );
    LUMEN_CHECK_EQ( Statements[2][0], "c" );
}

LUMEN_TEST( FConsoleTokenizer_Statements, LineBreaksSeparateAsSemicolonsDo )
{
    const auto Statements = Tokenize( "a 1\n\nb {\n\"K\": 1\n}\r\nc" );
    LUMEN_CHECK_EQ( Statements.size(), 3ULL );
    LUMEN_CHECK_EQ( Statements[0].size(), 2ULL );
    LUMEN_CHECK_EQ( Statements[1][1], "{\n\"K\": 1\n}" );
    LUMEN_CHECK_EQ( Statements[2][0], "c" );
}

LUMEN_TEST( FConsoleTokenizer_Quotes, KeepSpacesSemicolonsAndEscapes )
{
    const auto Statements = Tokenize( R"(echo "a b; c" "say \"hi\"" "tab\there" "C:\dir")" );
    LUMEN_CHECK_EQ( Statements.size(), 1ULL );
    LUMEN_CHECK_EQ( Statements[0].size(), 5ULL );
    LUMEN_CHECK_EQ( Statements[0][1], "a b; c" );
    LUMEN_CHECK_EQ( Statements[0][2], "say \"hi\"" );
    LUMEN_CHECK_EQ( Statements[0][3], "tab\there" );
    LUMEN_CHECK_EQ( Statements[0][4], "C:\\dir" );
}

LUMEN_TEST( FConsoleTokenizer_Quotes, EmptyQuotedTokenIsKeptAndRunsJoin )
{
    const auto Statements = Tokenize( R"(x "" pre"fix and"post)" );
    LUMEN_CHECK_EQ( Statements[0].size(), 3ULL );
    LUMEN_CHECK_EQ( Statements[0][1], "" );
    LUMEN_CHECK_EQ( Statements[0][2], "prefix andpost" );
}

LUMEN_TEST( FConsoleTokenizer_Quotes, UnterminatedQuoteNamesItsColumn )
{
    const auto Statements = DevConsole::TokenizeConsoleLine( "echo \"open" );
    LUMEN_CHECK_HAS_ERROR( Statements );
    LUMEN_CHECK_EQ( Statements.Error().Code, Script::EScriptErrorCode::InvalidArguments );
    LUMEN_CHECK_TRUE( Statements.Error().Message.find( "column 6" ) != FString::npos );
}

LUMEN_TEST( FConsoleTokenizer_Literals, BalancedBracesSurviveSpacesAndSemicolons )
{
    const auto Statements = Tokenize( R"(call Topic {"A": [1, 2; 3], "B": "}"} ; next)" );
    LUMEN_CHECK_EQ( Statements.size(), 2ULL );
    LUMEN_CHECK_EQ( Statements[0].size(), 3ULL );
    LUMEN_CHECK_EQ( Statements[0][2], R"({"A": [1, 2; 3], "B": "}"})" );
    LUMEN_CHECK_EQ( Statements[1][0], "next" );
}

LUMEN_TEST( FConsoleTokenizer_Literals, ArraysAreLiteralsToo )
{
    const auto Statements = Tokenize( "set Offsets [1, 2, 3]" );
    LUMEN_CHECK_EQ( Statements[0].size(), 3ULL );
    LUMEN_CHECK_EQ( Statements[0][2], "[1, 2, 3]" );
}

LUMEN_TEST( FConsoleTokenizer_Literals, UnterminatedLiteralNamesItsColumn )
{
    const auto Statements = DevConsole::TokenizeConsoleLine( "call T {\"A\": [1, 2}" );
    LUMEN_CHECK_HAS_ERROR( Statements );
    LUMEN_CHECK_EQ( Statements.Error().Code, Script::EScriptErrorCode::InvalidArguments );
    LUMEN_CHECK_TRUE( Statements.Error().Message.find( "column 8" ) != FString::npos );
}

LUMEN_TEST( FConsoleTokenizer_Literals, MismatchedCloserNamesItsColumn )
{
    const auto Statements = DevConsole::TokenizeConsoleLine( "call T {\"A\": 1]" );
    LUMEN_CHECK_HAS_ERROR( Statements );
    LUMEN_CHECK_EQ( Statements.Error().Code, Script::EScriptErrorCode::InvalidArguments );
    LUMEN_CHECK_TRUE( Statements.Error().Message.find( "mismatched ']'" ) != FString::npos );
    LUMEN_CHECK_TRUE( Statements.Error().Message.find( "column 8" ) != FString::npos );
}

LUMEN_TEST( FConsoleTokenizer_Literals, BracesInsideAWordAreOrdinary )
{
    const auto Statements = Tokenize( "echo a{b}c" );
    LUMEN_CHECK_EQ( Statements[0].size(), 2ULL );
    LUMEN_CHECK_EQ( Statements[0][1], "a{b}c" );
}

} // namespace Lumen

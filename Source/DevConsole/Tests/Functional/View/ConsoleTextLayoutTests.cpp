/**
 * @file ConsoleTextLayoutTests.cpp
 * @brief Wrapping of UTF-8 text on a cell grid.
 */

#include <View/ConsoleTextLayout.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

LUMEN_TEST( FConsoleTextLayout_Wrap, BreaksAtTheWidthAndAtLineBreaks )
{
    const TVector<FStringView> Rows = DevConsole::WrapText( "abcde\n\nf", 2ULL );
    LUMEN_CHECK_TRUE( Rows == TVector<FStringView>( { "ab", "cd", "e", "", "f" } ) );
    LUMEN_CHECK_TRUE( DevConsole::WrapText( "", 4ULL ) == TVector<FStringView>( { "" } ) );
    LUMEN_CHECK_TRUE( DevConsole::WrapText( "ab", 2ULL ) == TVector<FStringView>( { "ab" } ) );
    LUMEN_CHECK_TRUE( DevConsole::WrapText( "ab\n", 2ULL ) == TVector<FStringView>( { "ab", "" } ) );
}

LUMEN_TEST( FConsoleTextLayout_Wrap, NeverCutsACodePointAndSurvivesNoWidth )
{
    LUMEN_CHECK_TRUE( DevConsole::WrapText( "éàü", 2ULL ) == TVector<FStringView>( { "éà", "ü" } ) );
    LUMEN_CHECK_EQ( DevConsole::WrapText( "abc", 0ULL ).size(), 3ULL );
}

LUMEN_TEST( FConsoleTextLayout_Count, AgreesWithTheWrap )
{
    LUMEN_CHECK_EQ( DevConsole::CountColumns( "éàü" ), 3ULL );
    for ( const FStringView Line : { "", "a", "abc", "abcd", "abcdefg" } )
    {
        LUMEN_CHECK_EQ( DevConsole::CountWrappedRows( DevConsole::CountColumns( Line ), 3ULL ),
                        DevConsole::WrapText( Line, 3ULL ).size() );
    }
}

} // namespace Lumen

/**
 * @file StringUtilsReplaceTests.cpp
 * @brief Functional tests for ReplaceAll.
 */

#include <String/StringUtils.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

LUMEN_TEST( CoreStringUtilsReplace, ReplacesEveryOccurrence )
{
    LUMEN_CHECK_EQ( ReplaceAll( "Name = \"@Mod@\" # @Mod@", "@Mod@", "Rainbow" ), FString( "Name = \"Rainbow\" # Rainbow" ) );
    LUMEN_CHECK_EQ( ReplaceAll( "aaa", "a", "bb" ), FString( "bbbbbb" ) );
}

LUMEN_TEST( CoreStringUtilsReplace, LeavesTextWithoutThePatternUnchanged )
{
    LUMEN_CHECK_EQ( ReplaceAll( "Rainbow", "@Mod@", "X" ), FString( "Rainbow" ) );
    LUMEN_CHECK_EQ( ReplaceAll( "", "a", "b" ), FString( "" ) );
}

LUMEN_TEST( CoreStringUtilsReplace, AnEmptyPatternReplacesNothing )
{
    LUMEN_CHECK_EQ( ReplaceAll( "abc", "", "X" ), FString( "abc" ) );
}

LUMEN_TEST( CoreStringUtilsReplace, DoesNotRescanTheReplacementAndErasesWithAnEmptyOne )
{
    LUMEN_CHECK_EQ( ReplaceAll( "aa", "a", "aa" ), FString( "aaaa" ) );
    LUMEN_CHECK_EQ( ReplaceAll( "a-b-c", "-", "" ), FString( "abc" ) );
    LUMEN_CHECK_EQ( ReplaceAll( "aaa", "aa", "b" ), FString( "ba" ) );
}

} // namespace Lumen

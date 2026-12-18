/**
 * @file StringUtilsWildcardTests.cpp
 * @brief Functional tests for the glob matcher used by filters and permission patterns.
 */

#include <String/StringUtils.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

LUMEN_TEST( CoreStringUtilsWildcard, MatchesLiteralsExactly )
{
    LUMEN_CHECK_TRUE( MatchesWildcard( "World.Create", "World.Create" ) );
    LUMEN_CHECK_FALSE( MatchesWildcard( "World.Create", "World.Creat" ) );
    LUMEN_CHECK_FALSE( MatchesWildcard( "World.Create", "World.Created" ) );
    LUMEN_CHECK_FALSE( MatchesWildcard( "World.Create", "world.create" ) );
    LUMEN_CHECK_TRUE( MatchesWildcard( "", "" ) );
    LUMEN_CHECK_FALSE( MatchesWildcard( "", "A" ) );
    LUMEN_CHECK_FALSE( MatchesWildcard( "A", "" ) );
}

LUMEN_TEST( CoreStringUtilsWildcard, StarMatchesAnyRunIncludingEmpty )
{
    LUMEN_CHECK_TRUE( MatchesWildcard( "World.*", "World.Create" ) );
    LUMEN_CHECK_TRUE( MatchesWildcard( "World.*", "World." ) );
    LUMEN_CHECK_FALSE( MatchesWildcard( "World.*", "World" ) );
    LUMEN_CHECK_TRUE( MatchesWildcard( "*", "" ) );
    LUMEN_CHECK_TRUE( MatchesWildcard( "*", "Anything.At.All" ) );
    LUMEN_CHECK_TRUE( MatchesWildcard( "**", "A" ) );
    LUMEN_CHECK_TRUE( MatchesWildcard( "Renderer.Create*", "Renderer.CreatePrimitive" ) );
    LUMEN_CHECK_FALSE( MatchesWildcard( "Renderer.Create*", "Renderer.SetTechnique" ) );
    LUMEN_CHECK_TRUE( MatchesWildcard( "*.Create", "World.Create" ) );
    LUMEN_CHECK_TRUE( MatchesWildcard( "W*d.C*e", "World.Create" ) );
}

LUMEN_TEST( CoreStringUtilsWildcard, QuestionMarkMatchesExactlyOneCharacter )
{
    LUMEN_CHECK_TRUE( MatchesWildcard( "Input.?ey", "Input.Key" ) );
    LUMEN_CHECK_FALSE( MatchesWildcard( "Input.?ey", "Input.ey" ) );
    LUMEN_CHECK_FALSE( MatchesWildcard( "Input.?ey", "Input.Skey" ) );
    LUMEN_CHECK_TRUE( MatchesWildcard( "?", "A" ) );
    LUMEN_CHECK_FALSE( MatchesWildcard( "?", "" ) );
}

LUMEN_TEST( CoreStringUtilsWildcard, BacktracksAcrossRepeatedPrefixes )
{
    LUMEN_CHECK_TRUE( MatchesWildcard( "*ab*c", "aabababc" ) );
    LUMEN_CHECK_FALSE( MatchesWildcard( "*ab*c", "aababab" ) );
    LUMEN_CHECK_TRUE( MatchesWildcard( "a*a*a", "aaa" ) );
    LUMEN_CHECK_FALSE( MatchesWildcard( "a*a*a", "aa" ) );
}

} // namespace Lumen

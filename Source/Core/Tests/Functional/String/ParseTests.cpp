/**
 * @file ParseTests.cpp
 * @brief Contract tests for the safe numeric parsing helpers.
 */

#include <String/Parse.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

LUMEN_TEST( FParse, ReadsNumberAtOffset )
{
    USize Offset = 0U;
    UInt32 Value = 0U;
    LUMEN_CHECK_TRUE( ReadNumber( "  42rest", Offset, Value ) );
    LUMEN_CHECK_EQ( Value, 42U );
    LUMEN_CHECK_EQ( Offset, 4U );
}

LUMEN_TEST( FParse, RejectsNonDigitsAndOverflow )
{
    USize Offset = 0U;
    UInt32 Value = 0U;
    LUMEN_CHECK_FALSE( ReadNumber( "no digits", Offset, Value ) );
    LUMEN_CHECK_FALSE( ReadNumber( "4294967296", Offset, Value ) );
    LUMEN_CHECK_FALSE( ParseNumber( "4294967296" ).HasValue() );
}

LUMEN_TEST( FParse, ParsesWholeNumber )
{
    LUMEN_CHECK_EQ( ParseNumber( "123" ).ValueOr( 0U ), 123U );
    LUMEN_CHECK_FALSE( ParseNumber( "" ).HasValue() );
    LUMEN_CHECK_FALSE( ParseNumber( "12ab" ).HasValue() );
}

} // namespace Lumen

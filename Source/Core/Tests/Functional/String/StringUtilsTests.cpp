/**
 * @file StringUtilsTests.cpp
 * @brief Functional tests for digit classification and integer-to-string conversion.
 */

#include <Tests/UnitTest.hpp>

#include <String/StringUtils.hpp>

namespace Lumen
{

namespace
{

    LUMEN_TEST( CoreStringUtils, IsDecimalDigit )
    {
        LUMEN_CHECK( IsDecimalDigit( '0' ) );
        LUMEN_CHECK( IsDecimalDigit( '9' ) );
        LUMEN_CHECK_FALSE( IsDecimalDigit( 'a' ) );
        LUMEN_CHECK_FALSE( IsDecimalDigit( '/' ) );
        LUMEN_CHECK_FALSE( IsDecimalDigit( ':' ) );
    }

    LUMEN_TEST( CoreStringUtils, ToString )
    {
        LUMEN_CHECK_EQ( ToString( UInt64( 0ULL ) ), FString( "0" ) );
        LUMEN_CHECK_EQ( ToString( UInt64( 4294967295ULL ) ), FString( "4294967295" ) );
        LUMEN_CHECK_EQ( ToString( Int64( -42 ) ), FString( "-42" ) );
    }

} // namespace

} // namespace Lumen

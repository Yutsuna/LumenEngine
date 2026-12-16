/**
 * @file StringUtilsUTF16Tests.cpp
 * @brief Surrogate helpers, streamed UTF-16 decoding and control code points.
 */

#include <String/StringUtils.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    static_assert( IsHighSurrogate( 0xD800U ) and IsHighSurrogate( 0xDBFFU ) and not IsHighSurrogate( 0xDC00U ) );
    static_assert( IsLowSurrogate( 0xDC00U ) and IsLowSurrogate( 0xDFFFU ) and not IsLowSurrogate( 0xE000U ) );
    static_assert( CombineSurrogates( 0xD800U, 0xDC00U ) == 0x10000U );
    static_assert( CombineSurrogates( 0xDBFFU, 0xDFFFU ) == 0x10FFFFU );

    static_assert( IsControlCodePoint( 0x00U ) and IsControlCodePoint( 0x1FU ) and not IsControlCodePoint( 0x20U ) );
    static_assert( not IsControlCodePoint( 0x7EU ) and IsControlCodePoint( 0x7FU ) and IsControlCodePoint( 0x9FU ) );
    static_assert( not IsControlCodePoint( 0xA0U ) );

    LUMEN_TEST( CoreStringUtilsUTF16, DecodesBasicPlaneUnitsAndPairs )
    {
        UInt16 Pending = 0U;

        LUMEN_CHECK_EQ( DecodeUTF16( 0x00B2U, Pending ).ValueOr( 0U ), 0xB2U );
        LUMEN_CHECK_FALSE( DecodeUTF16( 0xD83DU, Pending ).HasValue() );
        LUMEN_CHECK_EQ( DecodeUTF16( 0xDE00U, Pending ).ValueOr( 0U ), 0x1F600U );
        LUMEN_CHECK_EQ( Pending, static_cast<UInt16>( 0U ) );
    }

    LUMEN_TEST( CoreStringUtilsUTF16, DropsUnpairedSurrogates )
    {
        UInt16 Pending = 0U;

        LUMEN_CHECK_FALSE( DecodeUTF16( 0xDE00U, Pending ).HasValue() );

        /** NOTE: A high surrogate followed by an ordinary unit is dropped, the unit is kept. */
        LUMEN_CHECK_FALSE( DecodeUTF16( 0xD83DU, Pending ).HasValue() );
        LUMEN_CHECK_EQ( DecodeUTF16( 0x0041U, Pending ).ValueOr( 0U ), 0x41U );
        LUMEN_CHECK_FALSE( DecodeUTF16( 0xDE00U, Pending ).HasValue() );

        /** NOTE: Of two high surrogates, the latest one pairs. */
        LUMEN_CHECK_FALSE( DecodeUTF16( 0xD800U, Pending ).HasValue() );
        LUMEN_CHECK_FALSE( DecodeUTF16( 0xD83DU, Pending ).HasValue() );
        LUMEN_CHECK_EQ( DecodeUTF16( 0xDE00U, Pending ).ValueOr( 0U ), 0x1F600U );
    }

} // namespace

} // namespace Lumen

/**
 * @file StringUtilsUTF8Tests.cpp
 * @brief Functional tests for UTF-8 decoding and its round trip with AppendUTF8.
 */

#include <String/StringUtils.hpp>

#include <Tests/UnitTest.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace
{

    constexpr UInt32 LastCodePoint      = 0x10FFFFU;
    constexpr UInt32 FirstSurrogate     = 0xD800U;
    constexpr UInt32 LastSurrogate      = 0xDFFFU;
    constexpr UInt32 ReplacementForTest = 0xFFFDU;

    [[nodiscard]] Bool IsSurrogate ( const UInt32 InCodePoint ) noexcept
    {
        return InCodePoint >= FirstSurrogate and InCodePoint <= LastSurrogate;
    }

    /** @brief Checks that the whole text is one sequence decoding to the expected code point. */
    void CheckDecodes ( const FStringView InText, const UInt32 InExpected )
    {
        USize Offset                    = 0U;
        const TOptional<UInt32> Decoded = DecodeUTF8( InText, Offset );
        LUMEN_CHECK_HAS_VALUE( Decoded );
        LUMEN_CHECK_EQ( *Decoded, InExpected );
        LUMEN_CHECK_EQ( Offset, InText.size() );
    }

    /** @brief Checks that the text is rejected at its first byte, consuming exactly that byte. */
    void CheckRejects ( const FStringView InText )
    {
        USize Offset = 0U;
        LUMEN_CHECK_FALSE( DecodeUTF8( InText, Offset ).HasValue() );
        LUMEN_CHECK_EQ( Offset, 1U );
    }

    /** @brief Decodes a whole text, substituting U+FFFD for every rejected byte. */
    [[nodiscard]] TVector<UInt32> DecodeAll ( const FStringView InText )
    {
        TVector<UInt32> CodePoints;
        for ( USize Offset = 0U; Offset < InText.size(); )
        {
            CodePoints.push_back( DecodeUTF8( InText, Offset ).ValueOr( ReplacementForTest ) );
        }
        return CodePoints;
    }

    LUMEN_TEST( CoreStringUtilsUTF8, DecodesEverySequenceLength )
    {
        CheckDecodes( "$", 0x24U );
        CheckDecodes( "\xC2\xB2", 0xB2U );
        CheckDecodes( "\xE4\xBD\xA0", 0x4F60U );
        CheckDecodes( "\xF0\x9F\x98\x80", 0x1F600U );
    }

    LUMEN_TEST( CoreStringUtilsUTF8, DecodesLengthBoundaries )
    {
        CheckDecodes( FStringView( "\0", 1U ), 0x0U );
        CheckDecodes( "\x7F", 0x7FU );
        CheckDecodes( "\xC2\x80", 0x80U );
        CheckDecodes( "\xDF\xBF", 0x7FFU );
        CheckDecodes( "\xE0\xA0\x80", 0x800U );
        CheckDecodes( "\xED\x9F\xBF", 0xD7FFU );
        CheckDecodes( "\xEE\x80\x80", 0xE000U );
        CheckDecodes( "\xEF\xBF\xBF", 0xFFFFU );
        CheckDecodes( "\xF0\x90\x80\x80", 0x10000U );
        CheckDecodes( "\xF4\x8F\xBF\xBF", LastCodePoint );
    }

    LUMEN_TEST( CoreStringUtilsUTF8, RejectsOverlongEncodings )
    {
        CheckRejects( "\xC0\x80" );
        CheckRejects( "\xC1\xBF" );
        CheckRejects( "\xE0\x80\x80" );
        CheckRejects( "\xE0\x9F\xBF" );
        CheckRejects( "\xF0\x80\x80\x80" );
        CheckRejects( "\xF0\x8F\xBF\xBF" );
    }

    LUMEN_TEST( CoreStringUtilsUTF8, RejectsSurrogatesAndOutOfRange )
    {
        CheckRejects( "\xED\xA0\x80" );
        CheckRejects( "\xED\xBF\xBF" );
        CheckRejects( "\xF4\x90\x80\x80" );
        CheckRejects( "\xF7\xBF\xBF\xBF" );
    }

    LUMEN_TEST( CoreStringUtilsUTF8, RejectsInvalidLeadBytes )
    {
        CheckRejects( "\x80" );
        CheckRejects( "\xBF" );
        CheckRejects( "\xF8\x88\x80\x80\x80" );
        CheckRejects( "\xFE" );
        CheckRejects( "\xFF" );
    }

    LUMEN_TEST( CoreStringUtilsUTF8, RejectsTruncatedSequences )
    {
        CheckRejects( "\xC2" );
        CheckRejects( "\xE4" );
        CheckRejects( "\xE4\xBD" );
        CheckRejects( "\xF0" );
        CheckRejects( "\xF0\x9F" );
        CheckRejects( "\xF0\x9F\x98" );
    }

    LUMEN_TEST( CoreStringUtilsUTF8, NeverReadsPastTheView )
    {
        /** NOTE: The missing continuation bytes exist in memory, just outside the view. */
        constexpr FStringView Complete = "\xF0\x9F\x98\x80";
        CheckRejects( Complete.substr( 0U, 3U ) );
    }

    LUMEN_TEST( CoreStringUtilsUTF8, RejectsMissingContinuation )
    {
        CheckRejects( "\xC2$" );
        CheckRejects( "\xE4\xBD$" );
        CheckRejects( "\xF0\x9F\x98$" );
        CheckRejects( "\xE4\xC2\xA9" );
    }

    LUMEN_TEST( CoreStringUtilsUTF8, LeavesOffsetUntouchedAtEnd )
    {
        USize Offset = 0U;
        LUMEN_CHECK_FALSE( DecodeUTF8( FStringView(), Offset ).HasValue() );
        LUMEN_CHECK_EQ( Offset, 0U );

        Offset = 1U;
        LUMEN_CHECK_FALSE( DecodeUTF8( "a", Offset ).HasValue() );
        LUMEN_CHECK_EQ( Offset, 1U );

        Offset = 7U;
        LUMEN_CHECK_FALSE( DecodeUTF8( "a", Offset ).HasValue() );
        LUMEN_CHECK_EQ( Offset, 7U );
    }

    LUMEN_TEST( CoreStringUtilsUTF8, DecodesMixedText )
    {
        const TVector<UInt32> Expected = { 'a', 0xB2U, 0x4F60U, 0x1F600U, 'z' };
        LUMEN_CHECK_TRUE( DecodeAll( "a\xC2\xB2\xE4\xBD\xA0\xF0\x9F\x98\x80z" ) == Expected );
    }

    LUMEN_TEST( CoreStringUtilsUTF8, ResynchronizesAfterMalformedBytes )
    {
        const TVector<UInt32> ExpectedTruncated = { ReplacementForTest, ReplacementForTest, 'a' };
        LUMEN_CHECK_TRUE( DecodeAll( "\xE4\xBD"
                                     "a" ) == ExpectedTruncated );

        const TVector<UInt32> ExpectedInterrupted = { ReplacementForTest, 0xA9U };
        LUMEN_CHECK_TRUE( DecodeAll( "\xE4\xC2\xA9" ) == ExpectedInterrupted );
    }

    LUMEN_TEST( CoreStringUtilsUTF8, RoundTripsEveryScalarValue )
    {
        FString Encoded;
        UInt32 MismatchCount = 0U;
        for ( UInt32 CodePoint = 0U; CodePoint <= LastCodePoint; ++CodePoint )
        {
            Encoded.clear();
            AppendUTF8( Encoded, CodePoint );

            USize Offset                    = 0U;
            const TOptional<UInt32> Decoded = DecodeUTF8( Encoded, Offset );
            const Bool bIsExpected          = IsSurrogate( CodePoint )
                                                  ? not Decoded.HasValue() and Offset == 1U
                                                  : Decoded.HasValue() and *Decoded == CodePoint and Offset == Encoded.size();
            MismatchCount += bIsExpected ? 0U : 1U;
        }
        LUMEN_CHECK_EQ( MismatchCount, 0U );
    }

} // namespace

} // namespace Lumen

/**
 * @file TextScannerTests.cpp
 * @brief Functional tests for generic text scanning and source cleanup.
 */

#include <String/TextScanner.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

LUMEN_TEST( CoreTextScanner, TracksCursorLineAndColumn )
{
    FTextScanner Scanner( "a\nbc" );
    LUMEN_CHECK_EQ( static_cast<Int32>( Scanner.Take() ), static_cast<Int32>( 'a' ) );
    LUMEN_CHECK_TRUE( Scanner.Eat( '\n' ) );
    LUMEN_CHECK_EQ( Scanner.GetLine(), 2U );
    LUMEN_CHECK_EQ( Scanner.GetColumn(), 1U );
    LUMEN_CHECK_TRUE( Scanner.Eat( FStringView( "bc" ) ) );
    LUMEN_CHECK_TRUE( Scanner.AtEnd() );
    LUMEN_CHECK_FALSE( Scanner.Eat( '\0' ) );
}

LUMEN_TEST( CoreTextScanner, ReadsLinesWithOriginalOffsets )
{
    FTextScanner Scanner( "first\n\nthird" );
    const FTextLine First = Scanner.ReadLine();
    const FTextLine Empty = Scanner.ReadLine();
    const FTextLine Third = Scanner.ReadLine();

    LUMEN_CHECK_EQ( First.Text, FStringView( "first" ) );
    LUMEN_CHECK_EQ( First.Line, 1U );
    LUMEN_CHECK_EQ( First.Offset, 0U );
    LUMEN_CHECK_TRUE( Empty.Text.empty() );
    LUMEN_CHECK_EQ( Empty.Line, 2U );
    LUMEN_CHECK_EQ( Empty.Offset, 6U );
    LUMEN_CHECK_EQ( Third.Text, FStringView( "third" ) );
    LUMEN_CHECK_EQ( Third.Line, 3U );
    LUMEN_CHECK_EQ( Third.Offset, 7U );
    LUMEN_CHECK_TRUE( Scanner.AtEnd() );
}

LUMEN_TEST( CoreTextScanner, ReadsIdentifiersAndUnsignedIntegers )
{
    USize Offset = 0U;
    LUMEN_CHECK_EQ( ReadIdentifier( "  sampler2D", Offset ), FStringView( "sampler2D" ) );
    LUMEN_CHECK_EQ( Offset, 11U );

    Offset                        = 0U;
    const TOptional<UInt32> Value = ReadUnsigned<UInt32>( " 42;", Offset );
    LUMEN_CHECK_HAS_VALUE( Value );
    LUMEN_CHECK_EQ( *Value, 42U );
    LUMEN_CHECK_EQ( Offset, 3U );

    Offset = 0U;
    LUMEN_CHECK_FALSE( ReadUnsigned<UInt32>( "99999999999999999999", Offset ).HasValue() );
}

LUMEN_TEST( CoreTextScanner, NormalizesEveryNewlineConvention )
{
    LUMEN_CHECK_EQ( NormalizeNewlines( "a\r\nb\rc\n" ), FString( "a\nb\nc\n" ) );
}

LUMEN_TEST( CoreTextScanner, StripsCommentsWithoutMovingSource )
{
    const FStringView Source( "a/* comment\ncontinued */b // tail\nc" );
    const FString Result = StripCStyleComments( Source );
    LUMEN_CHECK_EQ( Result.size(), Source.size() );
    LUMEN_CHECK_EQ( Result, FString( "a          \n            b        \nc" ) );
}

} // namespace Lumen

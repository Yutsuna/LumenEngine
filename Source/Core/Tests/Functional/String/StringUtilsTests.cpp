/**
 * @file StringUtilsTests.cpp
 * @brief Functional tests covering the full StringUtils public surface.
 */

#include <String/StringUtils.hpp>

#include <Tests/UnitTest.hpp>

#include <limits>

namespace Lumen
{

namespace
{

    /** @brief Widens a character so LUMEN_CHECK_EQ can print it (cmp_equal rejects plain char operands). */
    [[nodiscard]] constexpr Int32 AsCodePoint ( const AnsiChar InChar ) noexcept
    {
        return static_cast<Int32>( InChar );
    }

    LUMEN_TEST( CoreStringUtils, IsSpaceChar )
    {
        static_assert( IsSpace( ' ' ) );
        static_assert( IsSpace( '\t' ) );
        static_assert( not IsSpace( '\0' ) );

        LUMEN_CHECK_TRUE( IsSpace( ' ' ) );
        LUMEN_CHECK_TRUE( IsSpace( '\t' ) );
        LUMEN_CHECK_TRUE( IsSpace( '\n' ) );
        LUMEN_CHECK_TRUE( IsSpace( '\v' ) );
        LUMEN_CHECK_TRUE( IsSpace( '\f' ) );
        LUMEN_CHECK_TRUE( IsSpace( '\r' ) );

        LUMEN_CHECK_FALSE( IsSpace( '\0' ) );
        LUMEN_CHECK_FALSE( IsSpace( '\b' ) );
        LUMEN_CHECK_FALSE( IsSpace( '!' ) );
        LUMEN_CHECK_FALSE( IsSpace( '/' ) );
        LUMEN_CHECK_FALSE( IsSpace( '0' ) );
        LUMEN_CHECK_FALSE( IsSpace( 'A' ) );
        LUMEN_CHECK_FALSE( IsSpace( 'z' ) );
        LUMEN_CHECK_FALSE( IsSpace( '~' ) );
        LUMEN_CHECK_FALSE( IsSpace( static_cast<AnsiChar>( 0x7F ) ) );
        LUMEN_CHECK_FALSE( IsSpace( static_cast<AnsiChar>( 0xFF ) ) );
    }

    LUMEN_TEST( CoreStringUtils, IsSpaceCString )
    {
        static_assert( IsSpace( "" ) );
        static_assert( not IsSpace( static_cast<const AnsiChar *>( nullptr ) ) );

        const AnsiChar *const EmptyCString        = "";
        const AnsiChar *const AllSpaceCString     = " \t\n\v\f\r ";
        const AnsiChar *const LeadingSpaceString  = "  value";
        const AnsiChar *const TrailingSpaceString = "value  ";

        LUMEN_CHECK_FALSE( IsSpace( static_cast<const AnsiChar *>( nullptr ) ) );
        LUMEN_CHECK_TRUE( IsSpace( EmptyCString ) );
        LUMEN_CHECK_TRUE( IsSpace( " " ) );
        LUMEN_CHECK_TRUE( IsSpace( AllSpaceCString ) );
        LUMEN_CHECK_FALSE( IsSpace( LeadingSpaceString ) );
        LUMEN_CHECK_FALSE( IsSpace( TrailingSpaceString ) );
        LUMEN_CHECK_FALSE( IsSpace( "value" ) );
    }

    LUMEN_TEST( CoreStringUtils, IsDecimalDigit )
    {
        static_assert( IsDecimalDigit( '0' ) );
        static_assert( IsDecimalDigit( '9' ) );
        static_assert( not IsDecimalDigit( '/' ) );
        static_assert( not IsDecimalDigit( ':' ) );

        for ( AnsiChar Digit = '0'; Digit <= '9'; ++Digit )
        {
            LUMEN_CHECK_TRUE( IsDecimalDigit( Digit ) );
        }

        LUMEN_CHECK_FALSE( IsDecimalDigit( '\0' ) );
        LUMEN_CHECK_FALSE( IsDecimalDigit( ' ' ) );
        LUMEN_CHECK_FALSE( IsDecimalDigit( '/' ) );
        LUMEN_CHECK_FALSE( IsDecimalDigit( ':' ) );
        LUMEN_CHECK_FALSE( IsDecimalDigit( 'A' ) );
        LUMEN_CHECK_FALSE( IsDecimalDigit( 'a' ) );
        LUMEN_CHECK_FALSE( IsDecimalDigit( static_cast<AnsiChar>( 0xFF ) ) );
    }

    LUMEN_TEST( CoreStringUtils, IsSpaceStringView )
    {
        static_assert( IsSpace( FStringView() ) );
        static_assert( IsSpace( FStringView( " \t\n" ) ) );
        static_assert( not IsSpace( FStringView( " x" ) ) );

        LUMEN_CHECK_TRUE( IsSpace( FStringView() ) );
        LUMEN_CHECK_TRUE( IsSpace( FStringView( " \t\v\f\r\n" ) ) );
        LUMEN_CHECK_FALSE( IsSpace( FStringView( " x" ) ) );
        LUMEN_CHECK_FALSE( IsSpace( FStringView( "x " ) ) );
        LUMEN_CHECK_FALSE( IsSpace( FStringView( "x" ) ) );

        LUMEN_CHECK_FALSE( IsSpace( FStringView( "\0", 1U ) ) );
    }

    LUMEN_TEST( CoreStringUtils, ToLowerChar )
    {
        static_assert( ToLower( 'A' ) == 'a' );
        static_assert( ToLower( 'Z' ) == 'z' );
        static_assert( ToLower( 'a' ) == 'a' );
        static_assert( ToLower( '0' ) == '0' );
        static_assert( ToLower( '@' ) == '@' );
        static_assert( ToLower( '[' ) == '[' );

        LUMEN_CHECK_EQ( AsCodePoint( ToLower( 'A' ) ), AsCodePoint( 'a' ) );
        LUMEN_CHECK_EQ( AsCodePoint( ToLower( 'M' ) ), AsCodePoint( 'm' ) );
        LUMEN_CHECK_EQ( AsCodePoint( ToLower( 'Z' ) ), AsCodePoint( 'z' ) );
        LUMEN_CHECK_EQ( AsCodePoint( ToLower( 'a' ) ), AsCodePoint( 'a' ) );
        LUMEN_CHECK_EQ( AsCodePoint( ToLower( 'z' ) ), AsCodePoint( 'z' ) );
        LUMEN_CHECK_EQ( AsCodePoint( ToLower( '0' ) ), AsCodePoint( '0' ) );
        LUMEN_CHECK_EQ( AsCodePoint( ToLower( '_' ) ), AsCodePoint( '_' ) );
        LUMEN_CHECK_EQ( AsCodePoint( ToLower( ' ' ) ), AsCodePoint( ' ' ) );
        LUMEN_CHECK_EQ( AsCodePoint( ToLower( '@' ) ), AsCodePoint( '@' ) );
        LUMEN_CHECK_EQ( AsCodePoint( ToLower( '[' ) ), AsCodePoint( '[' ) );
        LUMEN_CHECK_EQ( AsCodePoint( ToLower( '\0' ) ), AsCodePoint( '\0' ) );
        LUMEN_CHECK_EQ( AsCodePoint( ToLower( static_cast<AnsiChar>( 0xFF ) ) ), AsCodePoint( static_cast<AnsiChar>( 0xFF ) ) );
        LUMEN_CHECK_EQ( AsCodePoint( ToLower( static_cast<AnsiChar>( 0x80 ) ) ), AsCodePoint( static_cast<AnsiChar>( 0x80 ) ) );
    }

    LUMEN_TEST( CoreStringUtils, IsAsciiIdentifierChar )
    {

        for ( AnsiChar Character = 'a'; Character <= 'z'; ++Character )
        {
            LUMEN_CHECK_TRUE( IsAsciiIdentifierChar( Character ) );
        }
        for ( AnsiChar Character = 'A'; Character <= 'Z'; ++Character )
        {
            LUMEN_CHECK_TRUE( IsAsciiIdentifierChar( Character ) );
        }
        LUMEN_CHECK_TRUE( IsAsciiIdentifierChar( '_' ) );

        for ( AnsiChar Digit = '0'; Digit <= '9'; ++Digit )
        {
            LUMEN_CHECK_FALSE( IsAsciiIdentifierChar( Digit ) );
        }
        LUMEN_CHECK_FALSE( IsAsciiIdentifierChar( '\0' ) );
        LUMEN_CHECK_FALSE( IsAsciiIdentifierChar( ' ' ) );
        LUMEN_CHECK_FALSE( IsAsciiIdentifierChar( '-' ) );
        LUMEN_CHECK_FALSE( IsAsciiIdentifierChar( '$' ) );
        LUMEN_CHECK_FALSE( IsAsciiIdentifierChar( static_cast<AnsiChar>( 0xFF ) ) );
    }

    LUMEN_TEST( CoreStringUtils, IsPlainName )
    {
        for ( const FStringView Name : { "Rainbow", "rain_bow-2", "_", "7", "Z-" } )
        {
            LUMEN_CHECK_TRUE( IsPlainName( Name ) );
        }
        for ( const FStringView Name : { "", "-lead", "a b", "a.b", "../x", "a/b", "C:x", "a*", "\xC3\xA9" } )
        {
            LUMEN_CHECK_FALSE( IsPlainName( Name ) );
        }
        LUMEN_CHECK_FALSE( IsPlainName( FStringView( "a\0b", 3ULL ) ) );
        static_assert( IsPlainName( "Boss" ) and not IsPlainName( "Boss.json" ) );
    }

    LUMEN_TEST( CoreStringUtils, SkipWhitespace )
    {
        static_assert( SkipWhitespace( FStringView( "   text" ) ) == 3U );
        static_assert( SkipWhitespace( FStringView( " \t\n\r" ) ) == 4U );
        static_assert( SkipWhitespace( FStringView() ) == 0U );
        static_assert( SkipWhitespace( FStringView( "abc" ), 10U ) == 10U );

        LUMEN_CHECK_EQ( SkipWhitespace( FStringView( "   abc" ) ), 3U );
        LUMEN_CHECK_EQ( SkipWhitespace( FStringView( "abc" ) ), 0U );
        LUMEN_CHECK_EQ( SkipWhitespace( FStringView() ), 0U );
        LUMEN_CHECK_EQ( SkipWhitespace( FStringView( " \t\v\f\r\nX" ) ), 6U );
        LUMEN_CHECK_EQ( SkipWhitespace( FStringView( "   " ) ), 3U );

        const FStringView Source( "xx  yy" );
        LUMEN_CHECK_EQ( SkipWhitespace( Source, 2U ), 4U );
        LUMEN_CHECK_EQ( SkipWhitespace( Source, 0U ), 0U );
        LUMEN_CHECK_EQ( SkipWhitespace( Source, Source.size() ), Source.size() );
        LUMEN_CHECK_EQ( SkipWhitespace( Source, Source.size() + 5U ), Source.size() + 5U );
    }

    LUMEN_TEST( CoreStringUtils, ToLowerString )
    {
        static_assert( ToLower( FStringView( "AbC" ) ) == FString( "abc" ) );

        LUMEN_CHECK_EQ( ToLower( FStringView() ), FString() );
        LUMEN_CHECK_EQ( ToLower( FStringView( "Hello, World!" ) ), FString( "hello, world!" ) );
        LUMEN_CHECK_EQ( ToLower( FStringView( "ABC XYZ 123" ) ), FString( "abc xyz 123" ) );
        LUMEN_CHECK_EQ( ToLower( FStringView( "already lower" ) ), FString( "already lower" ) );

        const FString WithEmbeddedNull = ToLower( FStringView( "A\0B", 3U ) );
        LUMEN_CHECK_EQ( WithEmbeddedNull.size(), 3U );
        LUMEN_CHECK_EQ( WithEmbeddedNull, FString( "a\0b", 3U ) );
    }

    LUMEN_TEST( CoreStringUtils, ToLowerInline )
    {
        FString Text( "MiXeD 42" );
        ToLowerInline( Text );
        LUMEN_CHECK_EQ( Text, FString( "mixed 42" ) );

        ToLowerInline( Text );
        LUMEN_CHECK_EQ( Text, FString( "mixed 42" ) );

        FString Empty;
        ToLowerInline( Empty );
        LUMEN_CHECK_TRUE( Empty.empty() );

        const FString NonAscii( 1U, static_cast<AnsiChar>( 0xFF ) );
        FString TextWithNonAscii = NonAscii;
        ToLowerInline( TextWithNonAscii );
        LUMEN_CHECK_EQ( TextWithNonAscii, NonAscii );
    }

    LUMEN_TEST( CoreStringUtils, EqualsIgnoreCase )
    {
        static_assert( EqualsIgnoreCase( FStringView( "AbC" ), FStringView( "aBc" ) ) );
        static_assert( not EqualsIgnoreCase( FStringView( "abc" ), FStringView( "abd" ) ) );
        static_assert( not EqualsIgnoreCase( FStringView( "abc" ), FStringView( "abcd" ) ) );

        LUMEN_CHECK_TRUE( EqualsIgnoreCase( FStringView( "Hello" ), FStringView( "hello" ) ) );
        LUMEN_CHECK_TRUE( EqualsIgnoreCase( FStringView( "HELLO 123!" ), FStringView( "hello 123!" ) ) );
        LUMEN_CHECK_TRUE( EqualsIgnoreCase( FStringView(), FStringView() ) );
        LUMEN_CHECK_FALSE( EqualsIgnoreCase( FStringView( "abc" ), FStringView( "abcd" ) ) );
        LUMEN_CHECK_FALSE( EqualsIgnoreCase( FStringView( "abc" ), FStringView( "abd" ) ) );
        LUMEN_CHECK_TRUE( EqualsIgnoreCase( FStringView( "A\0B", 3U ), FStringView( "a\0b", 3U ) ) );
        LUMEN_CHECK_FALSE( EqualsIgnoreCase( FStringView( "a\0B", 3U ), FStringView( "a b", 3U ) ) );
    }

    LUMEN_TEST( CoreStringUtils, StartsWithIgnoreCase )
    {
        static_assert( StartsWithIgnoreCase( FStringView( "Renderer.Create" ), FStringView( "renderer." ) ) );
        static_assert( StartsWithIgnoreCase( FStringView( "abc" ), FStringView() ) );
        static_assert( not StartsWithIgnoreCase( FStringView( "ab" ), FStringView( "abc" ) ) );

        LUMEN_CHECK_TRUE( StartsWithIgnoreCase( FStringView( "Hello" ), FStringView( "HELLO" ) ) );
        LUMEN_CHECK_TRUE( StartsWithIgnoreCase( FStringView(), FStringView() ) );
        LUMEN_CHECK_FALSE( StartsWithIgnoreCase( FStringView( "Hello" ), FStringView( "ello" ) ) );
    }

    LUMEN_TEST( CoreStringUtils, AppendSeparated )
    {
        FString List;
        AppendSeparated( List, "first", ", " );
        LUMEN_CHECK_EQ( List, FString( "first" ) );
        AppendSeparated( List, "second", ", " );
        LUMEN_CHECK_EQ( List, FString( "first, second" ) );
    }

    LUMEN_TEST( CoreStringUtils, JoinStrings )
    {
        LUMEN_CHECK_EQ( JoinStrings( TVector<FString>{}, ", " ), FString() );
        LUMEN_CHECK_EQ( JoinStrings( TVector<FString>{ "one" }, ", " ), FString( "one" ) );

        /** NOTE: An empty item still counts: it keeps its separators. */
        LUMEN_CHECK_EQ( JoinStrings( TVector<FString>{ "", "b", "" }, "|" ), FString( "|b|" ) );

        const TVector<UInt32> Numbers{ 1U, 2U, 3U };
        LUMEN_CHECK_EQ( JoinStrings( Numbers, "+",
                                     [] ( const UInt32 InNumber ) noexcept -> FString
        {
            return ToString( UInt64{ InNumber } );
        } ),
                        FString( "1+2+3" ) );
    }

    LUMEN_TEST( CoreStringUtils, ToStringUnsigned )
    {
        LUMEN_CHECK_EQ( ToString( UInt64( 0ULL ) ), FString( "0" ) );
        LUMEN_CHECK_EQ( ToString( UInt64( 9ULL ) ), FString( "9" ) );
        LUMEN_CHECK_EQ( ToString( UInt64( 10ULL ) ), FString( "10" ) );
        LUMEN_CHECK_EQ( ToString( UInt64( 4294967295ULL ) ), FString( "4294967295" ) );
        LUMEN_CHECK_EQ( ToString( UInt64( 18446744073709551615ULL ) ), FString( "18446744073709551615" ) );
    }

    LUMEN_TEST( CoreStringUtils, ToStringSigned )
    {
        LUMEN_CHECK_EQ( ToString( Int64( 0 ) ), FString( "0" ) );
        LUMEN_CHECK_EQ( ToString( Int64( 1 ) ), FString( "1" ) );
        LUMEN_CHECK_EQ( ToString( Int64( 42 ) ), FString( "42" ) );
        LUMEN_CHECK_EQ( ToString( Int64( -1 ) ), FString( "-1" ) );
        LUMEN_CHECK_EQ( ToString( Int64( -42 ) ), FString( "-42" ) );
        LUMEN_CHECK_EQ( ToString( Int64( 9223372036854775807LL ) ), FString( "9223372036854775807" ) );
        LUMEN_CHECK_EQ( ToString( Int64( -9223372036854775807LL - 1 ) ), FString( "-9223372036854775808" ) );
    }

    LUMEN_TEST( CoreStringUtils, TrimBlanks )
    {
        static_assert( TrimBlanks( FStringView() ).empty() );
        static_assert( TrimBlanks( FStringView( "  value  " ) ) == FStringView( "value" ) );
        static_assert( TrimBlanks( FStringView( " \t " ) ).empty() );

        LUMEN_CHECK_EQ( TrimBlanks( FStringView() ), FStringView() );
        LUMEN_CHECK_EQ( TrimBlanks( FStringView( "value" ) ), FStringView( "value" ) );
        LUMEN_CHECK_EQ( TrimBlanks( FStringView( "  value" ) ), FStringView( "value" ) );
        LUMEN_CHECK_EQ( TrimBlanks( FStringView( "value  " ) ), FStringView( "value" ) );
        LUMEN_CHECK_EQ( TrimBlanks( FStringView( "\t value \t" ) ), FStringView( "value" ) );
        LUMEN_CHECK_EQ( TrimBlanks( FStringView( " \t " ) ), FStringView() );
        LUMEN_CHECK_EQ( TrimBlanks( FStringView( " a b " ) ), FStringView( "a b" ) );

        /** NOTE: Only blanks (space/tab) are trimmed; other whitespace is kept. */
        LUMEN_CHECK_EQ( TrimBlanks( FStringView( "\nvalue\n" ) ), FStringView( "\nvalue\n" ) );
    }

    LUMEN_TEST( CoreStringUtils, StripParam )
    {
        static_assert( StripParam( FStringView() ).empty() );
        static_assert( StripParam( FStringView( "  value" ) ) == FStringView( "value" ) );
        static_assert( StripParam( FStringView( "   " ) ).empty() );

        LUMEN_CHECK_EQ( StripParam( FStringView() ), FStringView() );
        LUMEN_CHECK_EQ( StripParam( FStringView( "value" ) ), FStringView( "value" ) );
        LUMEN_CHECK_EQ( StripParam( FStringView( "  value" ) ), FStringView( "value" ) );
        LUMEN_CHECK_EQ( StripParam( FStringView( "   " ) ), FStringView() );
        LUMEN_CHECK_EQ( StripParam( FStringView( " foo bar " ) ), FStringView( "foo bar " ) );

        LUMEN_CHECK_EQ( StripParam( FStringView( "\tvalue" ) ), FStringView( "\tvalue" ) );
    }

    LUMEN_TEST( CoreStringUtils, StripDashes )
    {
        static_assert( StripDashes( FStringView( "--foo" ) ) == FStringView( "foo" ) );
        static_assert( StripDashes( FStringView( "-foo" ) ) == FStringView( "foo" ) );

        LUMEN_CHECK_EQ( StripDashes( FStringView( "--foo" ) ), FStringView( "foo" ) );
        LUMEN_CHECK_EQ( StripDashes( FStringView( "-foo" ) ), FStringView( "foo" ) );
        LUMEN_CHECK_EQ( StripDashes( FStringView( "-" ) ), FStringView() );
        LUMEN_CHECK_EQ( StripDashes( FStringView( "--" ) ), FStringView() );
        LUMEN_CHECK_EQ( StripDashes( FStringView( "---foo" ) ), FStringView( "-foo" ) );
        LUMEN_CHECK_EQ( StripDashes( FStringView() ), FStringView() );

        LUMEN_CHECK_EQ( StripDashes( FStringView( "foo" ) ), FStringView() );
    }

    LUMEN_TEST( CoreStringUtils, AsOption )
    {
        static_assert( AsOption( "--foo" ) == FStringView( "foo" ) );
        static_assert( AsOption( "foo" ).empty() );
        static_assert( AsOption( static_cast<const AnsiChar *>( nullptr ) ).empty() );

        LUMEN_CHECK_EQ( AsOption( static_cast<const AnsiChar *>( nullptr ) ), FStringView() );
        LUMEN_CHECK_EQ( AsOption( "" ), FStringView() );
        LUMEN_CHECK_EQ( AsOption( "foo" ), FStringView() );
        LUMEN_CHECK_EQ( AsOption( "-foo" ), FStringView( "foo" ) );
        LUMEN_CHECK_EQ( AsOption( "--foo" ), FStringView( "foo" ) );
        LUMEN_CHECK_EQ( AsOption( "-" ), FStringView() );
        LUMEN_CHECK_EQ( AsOption( "--" ), FStringView() );
        LUMEN_CHECK_EQ( AsOption( "---foo" ), FStringView( "-foo" ) );
    }

    LUMEN_TEST( CoreStringUtils, AppendCStringHappyPath )
    {
        AnsiChar Buffer[8] = {};
        USize Offset       = 0U;
        LUMEN_CHECK_TRUE( AppendCString( Buffer, Offset, 8U, "hello" ) );
        LUMEN_CHECK_EQ( Offset, 5U );
        LUMEN_CHECK_EQ( FString( Buffer ), FString( "hello" ) );

        AnsiChar PrefixedBuffer[8] = { 'a', 'b', '\0', '\0', '\0', '\0', '\0', '\0' };
        USize PrefixedOffset       = 2U;
        LUMEN_CHECK_TRUE( AppendCString( PrefixedBuffer, PrefixedOffset, 8U, "cd" ) );
        LUMEN_CHECK_EQ( PrefixedOffset, 4U );
        LUMEN_CHECK_EQ( FString( PrefixedBuffer ), FString( "abcd" ) );
    }

    LUMEN_TEST( CoreStringUtils, AppendCStringEmptyAndExactFit )
    {
        AnsiChar Buffer[2] = { 'X', 'X' };
        USize Offset       = 0U;
        LUMEN_CHECK_TRUE( AppendCString( Buffer, Offset, 2U, "" ) );
        LUMEN_CHECK_EQ( Offset, 0U );
        LUMEN_CHECK_EQ( FString( Buffer ), FString() );

        AnsiChar ExactBuffer[4] = {};
        USize ExactOffset       = 0U;
        LUMEN_CHECK_TRUE( AppendCString( ExactBuffer, ExactOffset, 4U, "abc" ) );
        LUMEN_CHECK_EQ( ExactOffset, 3U );
        LUMEN_CHECK_EQ( FString( ExactBuffer ), FString( "abc" ) );

        AnsiChar OneByteBuffer[1] = { 'X' };
        USize OneByteOffset       = 0U;
        LUMEN_CHECK_TRUE( AppendCString( OneByteBuffer, OneByteOffset, 1U, "" ) );
        LUMEN_CHECK_EQ( OneByteOffset, 0U );
        LUMEN_CHECK_EQ( AsCodePoint( OneByteBuffer[0] ), AsCodePoint( '\0' ) );
    }

    LUMEN_TEST( CoreStringUtils, AppendCStringRejectsInvalidInputs )
    {
        AnsiChar Buffer[4] = {};
        USize Offset       = 0U;

        LUMEN_CHECK_FALSE( AppendCString( nullptr, Offset, 4U, "abc" ) );
        LUMEN_CHECK_EQ( Offset, 0U );
        LUMEN_CHECK_FALSE( AppendCString( Buffer, Offset, 4U, nullptr ) );
        LUMEN_CHECK_EQ( Offset, 0U );
        LUMEN_CHECK_FALSE( AppendCString( Buffer, Offset, 0U, "abc" ) );
        LUMEN_CHECK_EQ( Offset, 0U );

        Buffer[3] = 'Z';
        LUMEN_CHECK_FALSE( AppendCString( Buffer, Offset, 4U, "abcd" ) );
        LUMEN_CHECK_EQ( AsCodePoint( Buffer[3] ), AsCodePoint( 'Z' ) );
        LUMEN_CHECK_TRUE( Offset < 4U );

        AnsiChar OneByteBuffer[1] = { 'X' };
        USize OneByteOffset       = 0U;
        LUMEN_CHECK_FALSE( AppendCString( OneByteBuffer, OneByteOffset, 1U, "a" ) );
        LUMEN_CHECK_EQ( OneByteOffset, 0U );
        LUMEN_CHECK_EQ( AsCodePoint( OneByteBuffer[0] ), AsCodePoint( 'X' ) );
    }

    LUMEN_TEST( CoreStringUtils, AppendUInt64HappyPath )
    {
        AnsiChar Buffer[32] = {};
        USize Offset        = 0U;

        LUMEN_CHECK_TRUE( AppendUInt64( Buffer, Offset, 32U, UInt64( 0ULL ) ) );
        LUMEN_CHECK_EQ( Offset, 1U );
        LUMEN_CHECK_EQ( FString( Buffer ), FString( "0" ) );

        Offset = 0U;
        LUMEN_CHECK_TRUE( AppendUInt64( Buffer, Offset, 32U, UInt64( 4294967295ULL ) ) );
        LUMEN_CHECK_EQ( Offset, 10U );
        LUMEN_CHECK_EQ( FString( Buffer ), FString( "4294967295" ) );

        Offset = 0U;
        LUMEN_CHECK_TRUE( AppendUInt64( Buffer, Offset, 32U, UInt64( 18446744073709551615ULL ) ) );
        LUMEN_CHECK_EQ( Offset, 20U );
        LUMEN_CHECK_EQ( FString( Buffer ), FString( "18446744073709551615" ) );
    }

    LUMEN_TEST( CoreStringUtils, AppendUInt64Sequential )
    {
        AnsiChar Buffer[16] = {};
        USize Offset        = 0U;
        LUMEN_CHECK_TRUE( AppendCString( Buffer, Offset, 16U, "N=" ) );
        LUMEN_CHECK_TRUE( AppendUInt64( Buffer, Offset, 16U, UInt64( 123ULL ) ) );
        LUMEN_CHECK_EQ( Offset, 5U );
        LUMEN_CHECK_EQ( FString( Buffer ), FString( "N=123" ) );
    }

    LUMEN_TEST( CoreStringUtils, AppendUInt64RejectsInvalidInputs )
    {
        AnsiChar Buffer[4] = {};
        USize Offset       = 0U;

        LUMEN_CHECK_FALSE( AppendUInt64( nullptr, Offset, 4U, UInt64( 7ULL ) ) );
        LUMEN_CHECK_EQ( Offset, 0U );
        LUMEN_CHECK_FALSE( AppendUInt64( Buffer, Offset, 0U, UInt64( 7ULL ) ) );
        LUMEN_CHECK_EQ( Offset, 0U );

        Offset = 3U;
        LUMEN_CHECK_FALSE( AppendUInt64( Buffer, Offset, 4U, UInt64( 7ULL ) ) );
        LUMEN_CHECK_EQ( Offset, 3U );

        Offset = 0U;
        LUMEN_CHECK_FALSE( AppendUInt64( Buffer, Offset, 4U, UInt64( 12345ULL ) ) );
        LUMEN_CHECK_EQ( Offset, 0U );

        Offset = 0U;
        LUMEN_CHECK_TRUE( AppendUInt64( Buffer, Offset, 4U, UInt64( 123ULL ) ) );
        LUMEN_CHECK_EQ( Offset, 3U );
        LUMEN_CHECK_EQ( FString( Buffer ), FString( "123" ) );
    }

    LUMEN_TEST( CoreStringUtils, AppendUTF8 )
    {
        FString Out;

        AppendUTF8( Out, '$' );
        LUMEN_CHECK_EQ( Out, FString( "$" ) );

        Out.clear();
        AppendUTF8( Out, 0xA9 );
        LUMEN_CHECK_EQ( Out, FString( "\xC2\xA9" ) );

        Out.clear();
        AppendUTF8( Out, 0x4F60 );
        LUMEN_CHECK_EQ( Out, FString( "\xE4\xBD\xA0" ) );

        Out.clear();
        AppendUTF8( Out, 0x1F600 );
        LUMEN_CHECK_EQ( Out, FString( "\xF0\x9F\x98\x80" ) );
    }

    LUMEN_TEST( CoreStringUtils, AppendBool )
    {
        FString Out;
        AppendBool( Out, true );
        LUMEN_CHECK_EQ( Out, FString( "true" ) );
        AppendBool( Out, false );
        LUMEN_CHECK_EQ( Out, FString( "truefalse" ) );
    }

    LUMEN_TEST( CoreStringUtils, AppendSignedInteger )
    {
        FString Out;

        AppendSignedInteger( Out, 0, false );
        LUMEN_CHECK_EQ( Out, FString( "0" ) );

        Out.clear();
        AppendSignedInteger( Out, 42, true );
        LUMEN_CHECK_EQ( Out, FString( "-42" ) );

        Out.clear();
        AppendSignedInteger( Out, 0, true );
        LUMEN_CHECK_EQ( Out, FString( "0" ) );

        Out.clear();
        AppendSignedInteger( Out, UInt64( 18446744073709551615ULL ), false );
        LUMEN_CHECK_EQ( Out, FString( "18446744073709551615" ) );
    }

    LUMEN_TEST( CoreStringUtils, AppendLine )
    {
        FString Out;

        AppendLine( Out, "first" );
        LUMEN_CHECK_EQ( Out, FString( "first" ) );

        AppendLine( Out, "second" );
        LUMEN_CHECK_EQ( Out, FString( "first\nsecond" ) );

        AppendLine( Out, "" );
        LUMEN_CHECK_EQ( Out, FString( "first\nsecond\n" ) );
    }

    LUMEN_TEST( CoreStringUtils, AppendJsonQuotedString )
    {
        FString Out;

        AppendJsonQuotedString( Out, "" );
        LUMEN_CHECK_EQ( Out, FString( "\"\"" ) );

        Out.clear();
        AppendJsonQuotedString( Out, "hello" );
        LUMEN_CHECK_EQ( Out, FString( "\"hello\"" ) );

        Out.clear();
        AppendJsonQuotedString( Out, "a\"b\\c" );
        LUMEN_CHECK_EQ( Out, FString( "\"a\\\"b\\\\c\"" ) );

        Out.clear();
        AppendJsonQuotedString( Out, "line1\nline2\t" );
        LUMEN_CHECK_EQ( Out, FString( "\"line1\\nline2\\t\"" ) );

        Out.clear();
        AppendJsonQuotedString( Out, FStringView( "a\x01\x1F"
                                                  "b",
                                                  4U ) );
        LUMEN_CHECK_EQ( Out, FString( "\"a\\u0001\\u001fb\"" ) );
    }

    LUMEN_TEST( CoreStringUtils, AppendFloatKindPreserving )
    {
        FString Out;

        AppendFloatKindPreserving( Out, 1.0, ".nan", ".inf" );
        LUMEN_CHECK_EQ( Out, FString( "1.0" ) );

        Out.clear();
        AppendFloatKindPreserving( Out, 3.14, ".nan", ".inf" );
        LUMEN_CHECK_EQ( Out, FString( "3.14" ) );

        Out.clear();
        AppendFloatKindPreserving( Out, 1e20, ".nan", ".inf" );
        LUMEN_CHECK_TRUE( Out.contains( 'e' ) or Out.contains( 'E' ) );

        Out.clear();
        AppendFloatKindPreserving( Out, std::numeric_limits<Float64>::quiet_NaN(), ".nan", ".inf" );
        LUMEN_CHECK_EQ( Out, FString( ".nan" ) );

        Out.clear();
        AppendFloatKindPreserving( Out, std::numeric_limits<Float64>::infinity(), ".nan", ".inf" );
        LUMEN_CHECK_EQ( Out, FString( ".inf" ) );

        Out.clear();
        AppendFloatKindPreserving( Out, -std::numeric_limits<Float64>::infinity(), ".nan", ".inf" );
        LUMEN_CHECK_EQ( Out, FString( "-.inf" ) );
    }

} // namespace

} // namespace Lumen

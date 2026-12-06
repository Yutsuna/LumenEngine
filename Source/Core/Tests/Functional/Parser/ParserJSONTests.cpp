/**
 * @file ParserJSONTests.cpp
 * @brief Unit tests for the JSON reader, writer and ToJSON convenience.
 */

#include <Parser/ParserJSON.hpp>
#include <Tests/UnitTest.hpp>

#include <cmath>

/**
 * Private
 */

namespace Lumen
{

namespace
{

    using namespace Parser;

    /**
     * ReadJSON: scalars
     */

    LUMEN_TEST( ParserJSON_ReadScalars, NullTrueFalse )
    {
        const auto Null = ReadJSON( "null" );
        LUMEN_CHECK_HAS_VALUE( Null );
        LUMEN_CHECK_EQ( Null->Kind, EValueKind::Null );

        const auto True = ReadJSON( "true" );
        LUMEN_CHECK_HAS_VALUE( True );
        LUMEN_CHECK_EQ( True->Kind, EValueKind::Bool );
        LUMEN_CHECK_TRUE( True->bBoolean );

        const auto False = ReadJSON( "false" );
        LUMEN_CHECK_HAS_VALUE( False );
        LUMEN_CHECK_FALSE( False->bBoolean );
    }

    LUMEN_TEST( ParserJSON_ReadScalars, IntegersKeepSignAndMagnitude )
    {
        const auto Positive = ReadJSON( "42" );
        LUMEN_CHECK_HAS_VALUE( Positive );
        LUMEN_CHECK_EQ( Positive->Kind, EValueKind::Integer );
        LUMEN_CHECK_EQ( Positive->Magnitude, 42ULL );
        LUMEN_CHECK_FALSE( Positive->bNegative );

        const auto Negative = ReadJSON( "-7" );
        LUMEN_CHECK_HAS_VALUE( Negative );
        LUMEN_CHECK_EQ( Negative->Magnitude, 7ULL );
        LUMEN_CHECK_TRUE( Negative->bNegative );
    }

    LUMEN_TEST( ParserJSON_ReadScalars, IntegerBoundsAreExact )
    {
        const auto UInt64Max = ReadJSON( "18446744073709551615" );
        LUMEN_CHECK_HAS_VALUE( UInt64Max );
        LUMEN_CHECK_EQ( UInt64Max->Kind, EValueKind::Integer );
        LUMEN_CHECK_EQ( UInt64Max->Magnitude, 18446744073709551615ULL );
        LUMEN_CHECK_FALSE( UInt64Max->bNegative );

        const auto Int64Min = ReadJSON( "-9223372036854775808" );
        LUMEN_CHECK_HAS_VALUE( Int64Min );
        LUMEN_CHECK_EQ( Int64Min->Kind, EValueKind::Integer );
        LUMEN_CHECK_EQ( Int64Min->Magnitude, 9223372036854775808ULL );
        LUMEN_CHECK_TRUE( Int64Min->bNegative );
    }

    LUMEN_TEST( ParserJSON_ReadScalars, IntegerBeyondUInt64FallsBackToFloat )
    {
        const auto Huge = ReadJSON( "99999999999999999999999999" );
        LUMEN_CHECK_HAS_VALUE( Huge );
        LUMEN_CHECK_EQ( Huge->Kind, EValueKind::Float );
    }

    LUMEN_TEST( ParserJSON_ReadScalars, Floats )
    {
        const auto Decimal = ReadJSON( "3.5" );
        LUMEN_CHECK_HAS_VALUE( Decimal );
        LUMEN_CHECK_EQ( Decimal->Kind, EValueKind::Float );
        LUMEN_CHECK_EQ( Decimal->Real, 3.5 );

        const auto Exponent = ReadJSON( "1e3" );
        LUMEN_CHECK_HAS_VALUE( Exponent );
        LUMEN_CHECK_EQ( Exponent->Kind, EValueKind::Float );
        LUMEN_CHECK_EQ( Exponent->Real, 1000.0 );

        const auto Negative = ReadJSON( "-0.25" );
        LUMEN_CHECK_HAS_VALUE( Negative );
        LUMEN_CHECK_EQ( Negative->Real, -0.25 );
    }

    LUMEN_TEST( ParserJSON_ReadScalars, StringWithEscapes )
    {
        const auto Simple = ReadJSON( "\"hello\"" );
        LUMEN_CHECK_HAS_VALUE( Simple );
        LUMEN_CHECK_EQ( Simple->Kind, EValueKind::String );
        LUMEN_CHECK_EQ( Simple->Text, "hello" );

        const auto Escapes = ReadJSON( "\"a\\n\\t\\\\\\\"b\"" );
        LUMEN_CHECK_HAS_VALUE( Escapes );
        LUMEN_CHECK_EQ( Escapes->Text, "a\n\t\\\"b" );
    }

    LUMEN_TEST( ParserJSON_ReadScalars, UnicodeEscapes )
    {
        const auto Ascii = ReadJSON( "\"\\u0041\"" );
        LUMEN_CHECK_HAS_VALUE( Ascii );
        LUMEN_CHECK_EQ( Ascii->Text, "A" );

        // U+1F600 encodes as F0 9F 98 80 in UTF-8.
        const auto SurrogatePair = ReadJSON( "\"\\uD83D\\uDE00\"" );
        LUMEN_CHECK_HAS_VALUE( SurrogatePair );
        LUMEN_CHECK_EQ( SurrogatePair->Text, "\xF0\x9F\x98\x80" );
    }

    /**
     * ReadJSON: structure
     */

    LUMEN_TEST( ParserJSON_ReadStructure, EmptyContainers )
    {
        const auto Object = ReadJSON( "{}" );
        LUMEN_CHECK_HAS_VALUE( Object );
        LUMEN_CHECK_EQ( Object->Kind, EValueKind::Object );
        LUMEN_CHECK_TRUE( Object->Keys.empty() );

        const auto Array = ReadJSON( "[]" );
        LUMEN_CHECK_HAS_VALUE( Array );
        LUMEN_CHECK_EQ( Array->Kind, EValueKind::Array );
        LUMEN_CHECK_TRUE( Array->Items.empty() );
    }

    LUMEN_TEST( ParserJSON_ReadStructure, NestedDocumentPreservesOrder )
    {
        const auto Doc = ReadJSON( R"({ "B": 2, "A": [ true, null, "x" ], "C": { "D": 1.5 } })" );
        LUMEN_CHECK_HAS_VALUE( Doc );
        LUMEN_CHECK_EQ( Doc->Kind, EValueKind::Object );
        LUMEN_CHECK_EQ( Doc->Keys.size(), 3U );
        LUMEN_CHECK_EQ( Doc->Keys[0], "B" );
        LUMEN_CHECK_EQ( Doc->Keys[1], "A" );
        LUMEN_CHECK_EQ( Doc->Keys[2], "C" );

        const FParserValue *Array = Doc->Find( "A" );
        LUMEN_CHECK_TRUE( Array != nullptr );
        LUMEN_CHECK_EQ( Array->Kind, EValueKind::Array );
        LUMEN_CHECK_EQ( Array->Items.size(), 3U );
        LUMEN_CHECK_TRUE( Array->Items[0].bBoolean );
        LUMEN_CHECK_EQ( Array->Items[1].Kind, EValueKind::Null );
        LUMEN_CHECK_EQ( Array->Items[2].Text, "x" );

        const FParserValue *Nested = Doc->Find( "C" );
        LUMEN_CHECK_TRUE( Nested != nullptr );
        const FParserValue *Leaf = Nested->Find( "D" );
        LUMEN_CHECK_TRUE( Leaf != nullptr );
        LUMEN_CHECK_EQ( Leaf->Real, 1.5 );
    }

    LUMEN_TEST( ParserJSON_ReadStructure, SurroundingWhitespaceAndBomAreIgnored )
    {
        const auto Spaced = ReadJSON( "  \n\t { \"A\" : 1 } \r\n " );
        LUMEN_CHECK_HAS_VALUE( Spaced );
        LUMEN_CHECK_TRUE( Spaced->HasKey( "A" ) );

        const auto Bom = ReadJSON( "\xEF\xBB\xBF{ \"A\": 1 }" );
        LUMEN_CHECK_HAS_VALUE( Bom );
        LUMEN_CHECK_EQ( Bom->Find( "A" )->Magnitude, 1ULL );
    }

    LUMEN_TEST( ParserJSON_ReadStructure, RecordsLocations )
    {
        const auto Doc = ReadJSON( "{\n  \"A\": 1\n}" );
        LUMEN_CHECK_HAS_VALUE( Doc );
        LUMEN_CHECK_EQ( Doc->Location.Line, 1U );
        LUMEN_CHECK_EQ( Doc->Find( "A" )->Location.Line, 2U );
    }

    /**
     * ReadJSON: failures
     */

    LUMEN_TEST( ParserJSON_ReadErrors, EmptyInput )
    {
        const auto Result = ReadJSON( "" );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

    LUMEN_TEST( ParserJSON_ReadErrors, TrailingCharacters )
    {
        const auto Result = ReadJSON( "1\n2" );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
        LUMEN_CHECK_EQ( Result.Error().Location.Line, 2U );
    }

    LUMEN_TEST( ParserJSON_ReadErrors, DuplicateKeyIsRejected )
    {
        const auto Result = ReadJSON( "{ \"A\": 1, \"A\": 2 }" );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::DuplicateKey );
    }

    LUMEN_TEST( ParserJSON_ReadErrors, UnterminatedString )
    {
        const auto Result = ReadJSON( "\"abc" );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

    LUMEN_TEST( ParserJSON_ReadErrors, RawControlCharacterInString )
    {
        const auto Result = ReadJSON( "\"a\x01b\"" );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

    LUMEN_TEST( ParserJSON_ReadErrors, UnknownEscape )
    {
        const auto Result = ReadJSON( "\"\\q\"" );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

    LUMEN_TEST( ParserJSON_ReadErrors, InvalidUnicodeEscapes )
    {
        const auto NotHex = ReadJSON( "\"\\uZZZZ\"" );
        LUMEN_CHECK_HAS_ERROR( NotHex );

        const auto LoneHigh = ReadJSON( "\"\\uD83D\"" );
        LUMEN_CHECK_HAS_ERROR( LoneHigh );

        const auto LoneLow = ReadJSON( "\"\\uDE00\"" );
        LUMEN_CHECK_HAS_ERROR( LoneLow );
    }

    LUMEN_TEST( ParserJSON_ReadErrors, InvalidNumber )
    {
        const auto Result = ReadJSON( "[1.2.3]" );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

    LUMEN_TEST( ParserJSON_ReadErrors, NestingDepthIsCapped )
    {
        FString Deep( 200, '[' );
        Deep.append( 200, ']' );
        const auto Result = ReadJSON( Deep );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

    /**
     * WriteJSON
     */

    LUMEN_TEST( ParserJSON_Write, CompactLayout )
    {
        const auto Doc = ReadJSON( R"({ "A": 1, "B": [ true, "x" ], "C": null })" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        const FString Written = WriteJSON( *Doc, FJSONOptions{ .bPretty = false } );
        LUMEN_CHECK_EQ( Written, R"({"A":1,"B":[true,"x"],"C":null})" );
    }

    LUMEN_TEST( ParserJSON_Write, PrettyLayoutWithIndent )
    {
        const auto Doc = ReadJSON( R"({ "A": 1 })" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( WriteJSON( *Doc, FJSONOptions{ .bPretty = true, .IndentSize = 4 } ), "{\n    \"A\": 1\n}" );
        LUMEN_CHECK_EQ( WriteJSON( *Doc, FJSONOptions{ .bPretty = true, .IndentSize = 2 } ), "{\n  \"A\": 1\n}" );
    }

    LUMEN_TEST( ParserJSON_Write, EscapesStrings )
    {
        const FParserValue Node = FParserValue::MakeString( FString( "a\"\\\n\t\x01" ) );
        LUMEN_CHECK_EQ( WriteJSON( Node, FJSONOptions{ .bPretty = false } ), R"("a\"\\\n\t\u0001")" );
    }

    LUMEN_TEST( ParserJSON_Write, NegativeIntegerKeepsSign )
    {
        const FParserValue Node = FParserValue::MakeInteger( 9223372036854775808ULL, true );
        LUMEN_CHECK_EQ( WriteJSON( Node, FJSONOptions{ .bPretty = false } ), "-9223372036854775808" );
    }

    LUMEN_TEST( ParserJSON_Write, NonFiniteFloatsBecomeNull )
    {
        const FParserValue Infinity = FParserValue::MakeFloat( HUGE_VAL );
        LUMEN_CHECK_EQ( WriteJSON( Infinity, FJSONOptions{ .bPretty = false } ), "null" );

        const FParserValue NotANumber = FParserValue::MakeFloat( HUGE_VAL - HUGE_VAL );
        LUMEN_CHECK_EQ( WriteJSON( NotANumber, FJSONOptions{ .bPretty = false } ), "null" );
    }

    LUMEN_TEST( ParserJSON_Write, EmptyContainersHaveNoBreaks )
    {
        LUMEN_CHECK_EQ( WriteJSON( FParserValue::MakeObject(), FJSONOptions{ .bPretty = true } ), "{}" );
        LUMEN_CHECK_EQ( WriteJSON( FParserValue::MakeArray(), FJSONOptions{ .bPretty = true } ), "[]" );
    }

    LUMEN_TEST( ParserJSON_RoundTrip, WriteThenReadPreservesDocument )
    {
        const auto Doc =
            ReadJSON( R"({ "S": "a\nb", "I": -42, "F": 2.5, "B": false, "N": null, "A": [ 1, 2 ], "O": { "K": "v" } })" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        const auto Reparsed = ReadJSON( WriteJSON( *Doc, FJSONOptions{ .bPretty = false } ) );
        LUMEN_CHECK_HAS_VALUE( Reparsed );
        LUMEN_CHECK_EQ( WriteJSON( *Reparsed, FJSONOptions{ .bPretty = false } ),
                        WriteJSON( *Doc, FJSONOptions{ .bPretty = false } ) );
    }

    /**
     * ToJSON
     */

#if LUMEN_HAS_REFLECTION
    /** NOLINTNEXTLINE */
    struct FJSONTestConfig
    {
        FString Title = "Lumen";
        Int32 Width   = 1280;
        Bool bFull    = false;
    };

    LUMEN_TEST( ParserJSON_ToJSON, SerializesReflectedValue )
    {
        const FString Written = ToJSON( FJSONTestConfig{}, FJSONOptions{ .bPretty = false } );

        LUMEN_CHECK_TRUE( Written.find( "\"Title\":\"Lumen\"" ) != FString::npos );
        LUMEN_CHECK_TRUE( Written.find( "\"Width\":1280" ) != FString::npos );
        LUMEN_CHECK_TRUE( Written.find( "\"bFull\":false" ) != FString::npos );
    }
#endif

} // namespace

} // namespace Lumen

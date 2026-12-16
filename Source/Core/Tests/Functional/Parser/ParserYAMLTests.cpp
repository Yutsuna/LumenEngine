/**
 * @file ParserYAMLTests.cpp
 * @brief Unit tests for the YAML reader and writer (configuration subset).
 */

#include <Parser/ParserYAML.hpp>
#include <Tests/UnitTest.hpp>

#include <Parser/ParserJSON.hpp>
#include <Parser/ParserPath.hpp>

#include <cmath>

/**
 * Private
 */

namespace Lumen
{

namespace
{

    using namespace Parser;

    /** @brief Canonical compact JSON form, used to compare two DOMs structurally. */
    [[nodiscard]] FString CanonicalJSON ( const FParserValue &InValue )
    {
        return WriteJSON( InValue, FJSONOptions{ .bPretty = false } );
    }

    /**
     * ReadYAML: scalars
     */

    LUMEN_TEST( ParserYAML_ReadScalars, PlainScalars )
    {
        const auto Doc = ReadYAML( "Int: 42\nNeg: -7\nFloat: 3.5\nHex: 0x10\nBool: true\nOff: false\nText: hello world\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( Doc->Find( "Int" )->Kind, EValueKind::Integer );
        LUMEN_CHECK_EQ( Doc->Find( "Int" )->Magnitude, 42ULL );
        LUMEN_CHECK_EQ( Doc->Find( "Neg" )->Magnitude, 7ULL );
        LUMEN_CHECK_TRUE( Doc->Find( "Neg" )->bNegative );
        LUMEN_CHECK_EQ( Doc->Find( "Float" )->Kind, EValueKind::Float );
        LUMEN_CHECK_EQ( Doc->Find( "Float" )->Real, 3.5 );
        LUMEN_CHECK_EQ( Doc->Find( "Hex" )->Magnitude, 16ULL );
        LUMEN_CHECK_TRUE( Doc->Find( "Bool" )->bBoolean );
        LUMEN_CHECK_FALSE( Doc->Find( "Off" )->bBoolean );
        LUMEN_CHECK_EQ( Doc->Find( "Text" )->Kind, EValueKind::String );
        LUMEN_CHECK_EQ( Doc->Find( "Text" )->Text, "hello world" );
    }

    LUMEN_TEST( ParserYAML_ReadScalars, NullSpellings )
    {
        const auto Doc = ReadYAML( "A: null\nB: ~\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( Doc->Find( "A" )->Kind, EValueKind::Null );
        LUMEN_CHECK_EQ( Doc->Find( "B" )->Kind, EValueKind::Null );
    }

    LUMEN_TEST( ParserYAML_ReadScalars, SpecialFloats )
    {
        const auto Doc = ReadYAML( "Pos: .inf\nNeg: -.inf\nNan: .nan\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_TRUE( std::isinf( Doc->Find( "Pos" )->Real ) );
        LUMEN_CHECK_TRUE( std::isinf( Doc->Find( "Neg" )->Real ) );
        LUMEN_CHECK_TRUE( Doc->Find( "Neg" )->Real < 0.0 );
        LUMEN_CHECK_TRUE( std::isnan( Doc->Find( "Nan" )->Real ) );
    }

    LUMEN_TEST( ParserYAML_ReadScalars, QuotedStrings )
    {
        const auto Doc = ReadYAML( "Single: 'hello world'\nDouble: \"a\\nb\"\nNumeric: \"123\"\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( Doc->Find( "Single" )->Text, "hello world" );
        LUMEN_CHECK_EQ( Doc->Find( "Double" )->Text, "a\nb" );
        LUMEN_CHECK_EQ( Doc->Find( "Numeric" )->Kind, EValueKind::String );
        LUMEN_CHECK_EQ( Doc->Find( "Numeric" )->Text, "123" );
    }

    /**
     * ReadYAML: structure
     */

    LUMEN_TEST( ParserYAML_ReadStructure, NestedBlockMappings )
    {
        const auto Doc = ReadYAML( "Window:\n  Width: 1280\n  Position:\n    X: 10\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        const FParserValue *Width    = FindPath( *Doc, "Window.Width" );
        const FParserValue *Position = FindPath( *Doc, "Window.Position.X" );
        LUMEN_CHECK_TRUE( Width != nullptr );
        LUMEN_CHECK_TRUE( Position != nullptr );
        LUMEN_CHECK_EQ( Width->Magnitude, 1280ULL );
        LUMEN_CHECK_EQ( Position->Magnitude, 10ULL );
    }

    LUMEN_TEST( ParserYAML_ReadStructure, BlockSequences )
    {
        const auto Doc = ReadYAML( "Ports:\n  - 1\n  - 2\n  - 3\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        const FParserValue *Ports = Doc->Find( "Ports" );
        LUMEN_CHECK_EQ( Ports->Kind, EValueKind::Array );
        LUMEN_CHECK_EQ( Ports->Items.size(), 3U );
        LUMEN_CHECK_EQ( Ports->Items[0].Magnitude, 1ULL );
        LUMEN_CHECK_EQ( Ports->Items[2].Magnitude, 3ULL );
    }

    LUMEN_TEST( ParserYAML_ReadStructure, CompactSequenceItems )
    {
        const auto Doc = ReadYAML( "Servers:\n  - Name: a\n    Port: 1\n  - Name: b\n    Port: 2\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        const FParserValue *Servers = Doc->Find( "Servers" );
        LUMEN_CHECK_EQ( Servers->Kind, EValueKind::Array );
        LUMEN_CHECK_EQ( Servers->Items.size(), 2U );
        LUMEN_CHECK_EQ( Servers->Items[0].Find( "Name" )->Text, "a" );
        LUMEN_CHECK_EQ( Servers->Items[1].Find( "Port" )->Magnitude, 2ULL );
    }

    LUMEN_TEST( ParserYAML_ReadStructure, FlowCollections )
    {
        const auto Doc = ReadYAML( "List: [ 1, two, true ]\nMap: { X: 1, Y: 2 }\nNested: [ [ 1 ], { K: v } ]\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        const FParserValue *List = Doc->Find( "List" );
        LUMEN_CHECK_EQ( List->Kind, EValueKind::Array );
        LUMEN_CHECK_EQ( List->Items.size(), 3U );
        LUMEN_CHECK_EQ( List->Items[1].Text, "two" );

        const FParserValue *Map = Doc->Find( "Map" );
        LUMEN_CHECK_EQ( Map->Kind, EValueKind::Object );
        LUMEN_CHECK_EQ( Map->Find( "Y" )->Magnitude, 2ULL );

        const FParserValue *Nested = Doc->Find( "Nested" );
        LUMEN_CHECK_EQ( Nested->Items[0].Kind, EValueKind::Array );
        LUMEN_CHECK_EQ( Nested->Items[1].Find( "K" )->Text, "v" );
    }

    LUMEN_TEST( ParserYAML_ReadStructure, CommentsAndDocumentMarker )
    {
        const auto Doc = ReadYAML( "---\n# header\nA: 1 # trailing\n# footer\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( Doc->Find( "A" )->Magnitude, 1ULL );
        LUMEN_CHECK_EQ( Doc->Keys.size(), 1U );
    }

    LUMEN_TEST( ParserYAML_ReadStructure, Utf8BomIsStripped )
    {
        const auto Doc = ReadYAML( "\xEF\xBB\xBF"
                                   "A: 1\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );
        LUMEN_CHECK_EQ( Doc->Find( "A" )->Magnitude, 1ULL );
    }

    /**
     * ReadYAML: failures
     */

    LUMEN_TEST( ParserYAML_ReadErrors, TabInIndentation )
    {
        const auto Result = ReadYAML( "Window:\n\tWidth: 1280\n" );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

    LUMEN_TEST( ParserYAML_ReadErrors, AnchorsAliasesAndTagsAreUnsupported )
    {
        LUMEN_CHECK_HAS_ERROR( ReadYAML( "A: &anchor 1\n" ) );
        LUMEN_CHECK_HAS_ERROR( ReadYAML( "A: *alias\n" ) );
        LUMEN_CHECK_HAS_ERROR( ReadYAML( "A: !tag 1\n" ) );
    }

    LUMEN_TEST( ParserYAML_ReadErrors, UnterminatedQuotedString )
    {
        const auto Result = ReadYAML( "A: \"abc\n" );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

    LUMEN_TEST( ParserYAML_ReadErrors, DuplicateKey )
    {
        const auto Result = ReadYAML( "A: 1\nA: 2\n" );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::DuplicateKey );
    }

    /**
     * WriteYAML
     */

    LUMEN_TEST( ParserYAML_Write, QuotesStringsThatWouldChangeType )
    {
        FParserValue Root = FParserValue::MakeObject();
        Root.Append( "BoolLike", FParserValue::MakeString( FString( "true" ) ) );
        Root.Append( "IntLike", FParserValue::MakeString( FString( "123" ) ) );
        Root.Append( "Plain", FParserValue::MakeString( FString( "hello" ) ) );

        const auto Reparsed = ReadYAML( WriteYAML( Root ) );
        LUMEN_CHECK_HAS_VALUE( Reparsed );
        LUMEN_CHECK_EQ( Reparsed->Find( "BoolLike" )->Kind, EValueKind::String );
        LUMEN_CHECK_EQ( Reparsed->Find( "BoolLike" )->Text, "true" );
        LUMEN_CHECK_EQ( Reparsed->Find( "IntLike" )->Kind, EValueKind::String );
        LUMEN_CHECK_EQ( Reparsed->Find( "IntLike" )->Text, "123" );
        LUMEN_CHECK_EQ( Reparsed->Find( "Plain" )->Text, "hello" );
    }

    LUMEN_TEST( ParserYAML_RoundTrip, FullDocument )
    {
        const auto Doc = ReadYAML( "Title: Lumen\nScale: 1.5\nWindow:\n  Width: 1280\n  Fullscreen: false\n"
                                   "Ports:\n  - 1\n  - 2\nServers:\n  - Name: a\n    Port: 1\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        const auto Reparsed = ReadYAML( WriteYAML( *Doc ) );
        LUMEN_CHECK_HAS_VALUE( Reparsed );
        LUMEN_CHECK_EQ( CanonicalJSON( *Reparsed ), CanonicalJSON( *Doc ) );
    }

    LUMEN_TEST( ParserYAML_RoundTrip, CustomIndentSize )
    {
        const auto Doc = ReadYAML( "Window:\n  Width: 1280\n  Position:\n    X: 10\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        const auto Reparsed = ReadYAML( WriteYAML( *Doc, 4 ) );
        LUMEN_CHECK_HAS_VALUE( Reparsed );
        LUMEN_CHECK_EQ( CanonicalJSON( *Reparsed ), CanonicalJSON( *Doc ) );
    }

} // namespace

} // namespace Lumen

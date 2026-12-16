/**
 * @file ParserTOMLTests.cpp
 * @brief Unit tests for the TOML reader and writer.
 */

#include <Parser/ParserTOML.hpp>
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
     * ReadTOML: values
     */

    LUMEN_TEST( ParserTOML_ReadValues, Integers )
    {
        const auto Doc = ReadTOML( "A = 42\nB = -7\nC = +13\nD = 1_000_000\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( Doc->Find( "A" )->Magnitude, 42ULL );
        LUMEN_CHECK_FALSE( Doc->Find( "A" )->bNegative );
        LUMEN_CHECK_EQ( Doc->Find( "B" )->Magnitude, 7ULL );
        LUMEN_CHECK_TRUE( Doc->Find( "B" )->bNegative );
        LUMEN_CHECK_EQ( Doc->Find( "C" )->Magnitude, 13ULL );
        LUMEN_CHECK_EQ( Doc->Find( "D" )->Magnitude, 1000000ULL );
    }

    LUMEN_TEST( ParserTOML_ReadValues, BasedIntegers )
    {
        const auto Doc = ReadTOML( "Hex = 0xDEAD\nOct = 0o755\nBin = 0b1101\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( Doc->Find( "Hex" )->Magnitude, 0xDEADULL );
        LUMEN_CHECK_EQ( Doc->Find( "Oct" )->Magnitude, 0755ULL );
        LUMEN_CHECK_EQ( Doc->Find( "Bin" )->Magnitude, 0b1101ULL );
    }

    LUMEN_TEST( ParserTOML_ReadValues, Floats )
    {
        const auto Doc = ReadTOML( "A = 3.5\nB = -0.25\nC = 1e3\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( Doc->Find( "A" )->Kind, EValueKind::Float );
        LUMEN_CHECK_EQ( Doc->Find( "A" )->Real, 3.5 );
        LUMEN_CHECK_EQ( Doc->Find( "B" )->Real, -0.25 );
        LUMEN_CHECK_EQ( Doc->Find( "C" )->Real, 1000.0 );
    }

    LUMEN_TEST( ParserTOML_ReadValues, InfinityAndNaN )
    {
        const auto Doc = ReadTOML( "Pos = inf\nNeg = -inf\nNan = nan\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_TRUE( std::isinf( Doc->Find( "Pos" )->Real ) );
        LUMEN_CHECK_TRUE( Doc->Find( "Pos" )->Real > 0.0 );
        LUMEN_CHECK_TRUE( std::isinf( Doc->Find( "Neg" )->Real ) );
        LUMEN_CHECK_TRUE( Doc->Find( "Neg" )->Real < 0.0 );
        LUMEN_CHECK_TRUE( std::isnan( Doc->Find( "Nan" )->Real ) );
    }

    LUMEN_TEST( ParserTOML_ReadValues, Booleans )
    {
        const auto Doc = ReadTOML( "On = true\nOff = false\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_TRUE( Doc->Find( "On" )->bBoolean );
        LUMEN_CHECK_FALSE( Doc->Find( "Off" )->bBoolean );
    }

    LUMEN_TEST( ParserTOML_ReadValues, BasicStringsEscape )
    {
        const auto Doc = ReadTOML( "A = \"a\\nb\"\nB = \"\\u0041\"\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( Doc->Find( "A" )->Text, "a\nb" );
        LUMEN_CHECK_EQ( Doc->Find( "B" )->Text, "A" );
    }

    LUMEN_TEST( ParserTOML_ReadValues, LiteralStringsKeepBackslashes )
    {
        const auto Doc = ReadTOML( "Path = 'C:\\temp\\file'\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( Doc->Find( "Path" )->Text, "C:\\temp\\file" );
    }

    /**
     * ReadTOML: structure
     */

    LUMEN_TEST( ParserTOML_ReadStructure, ArraysInlineAndMultiline )
    {
        const auto Doc = ReadTOML( "A = [ 1, 2, 3 ]\nB = [\n    \"x\",\n    \"y\",\n]\nC = { X = 1, Y = 2 }\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        const FParserValue *Flat = Doc->Find( "A" );
        LUMEN_CHECK_EQ( Flat->Kind, EValueKind::Array );
        LUMEN_CHECK_EQ( Flat->Items.size(), 3U );
        LUMEN_CHECK_EQ( Flat->Items[2].Magnitude, 3ULL );

        const FParserValue *Multi = Doc->Find( "B" );
        LUMEN_CHECK_EQ( Multi->Items.size(), 2U );
        LUMEN_CHECK_EQ( Multi->Items[0].Text, "x" );

        const FParserValue *Inline = Doc->Find( "C" );
        LUMEN_CHECK_EQ( Inline->Kind, EValueKind::Object );
        LUMEN_CHECK_EQ( Inline->Find( "Y" )->Magnitude, 2ULL );
    }

    LUMEN_TEST( ParserTOML_ReadStructure, TablesAndDottedKeys )
    {
        const auto Doc = ReadTOML( "Top = 1\n\n[Window]\nWidth = 1280\n\n[Window.Position]\nX = 10\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( Doc->Find( "Top" )->Magnitude, 1ULL );
        const FParserValue *Width    = FindPath( *Doc, "Window.Width" );
        const FParserValue *Position = FindPath( *Doc, "Window.Position.X" );
        LUMEN_CHECK_TRUE( Width != nullptr );
        LUMEN_CHECK_TRUE( Position != nullptr );
        LUMEN_CHECK_EQ( Width->Magnitude, 1280ULL );
        LUMEN_CHECK_EQ( Position->Magnitude, 10ULL );
    }

    LUMEN_TEST( ParserTOML_ReadStructure, DottedKeyAssignments )
    {
        const auto Doc = ReadTOML( "Window.Width = 1920\n\"Quoted Key\" = 5\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        const FParserValue *Width = FindPath( *Doc, "Window.Width" );
        LUMEN_CHECK_TRUE( Width != nullptr );
        LUMEN_CHECK_EQ( Width->Magnitude, 1920ULL );
        LUMEN_CHECK_EQ( Doc->Find( "Quoted Key" )->Magnitude, 5ULL );
    }

    LUMEN_TEST( ParserTOML_ReadStructure, CommentsAreIgnored )
    {
        const auto Doc = ReadTOML( "# header\nA = 1 # trailing\n# footer\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        LUMEN_CHECK_EQ( Doc->Find( "A" )->Magnitude, 1ULL );
        LUMEN_CHECK_EQ( Doc->Keys.size(), 1U );
    }

    LUMEN_TEST( ParserTOML_ReadStructure, Utf8BomIsStripped )
    {
        const auto Doc = ReadTOML( "\xEF\xBB\xBF"
                                   "A = 1\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );
        LUMEN_CHECK_EQ( Doc->Find( "A" )->Magnitude, 1ULL );
    }

    /**
     * ReadTOML: failures
     */

    LUMEN_TEST( ParserTOML_ReadErrors, MissingEquals )
    {
        const auto Result = ReadTOML( "Key 1\n" );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

    LUMEN_TEST( ParserTOML_ReadErrors, DuplicateKey )
    {
        const auto Result = ReadTOML( "A = 1\nA = 2\n" );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::DuplicateKey );
    }

    LUMEN_TEST( ParserTOML_ReadErrors, ArrayOfTablesIsUnsupported )
    {
        const auto Result = ReadTOML( "[[Products]]\nName = \"x\"\n" );
        LUMEN_CHECK_HAS_ERROR( Result );
    }

    LUMEN_TEST( ParserTOML_ReadErrors, DatetimeIsUnsupported )
    {
        const auto Result = ReadTOML( "When = 1979-05-27T07:32:00Z\n" );
        LUMEN_CHECK_HAS_ERROR( Result );
    }

    LUMEN_TEST( ParserTOML_ReadErrors, UnterminatedString )
    {
        const auto Result = ReadTOML( "A = \"abc\n" );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

    /**
     * WriteTOML
     */

    LUMEN_TEST( ParserTOML_Write, ScalarsComeBeforeTables )
    {
        const auto Doc = ReadTOML( "[Window]\nWidth = 1280\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );
        FParserValue Root = FParserValue::MakeObject();
        Root.Append( "Title", FParserValue::MakeString( FString( "Lumen" ) ) );
        Root.Append( "Window", *Doc->Find( "Window" ) );

        const FString Written = WriteTOML( Root );
        const USize ScalarAt  = Written.find( "Title" );
        const USize TableAt   = Written.find( "[Window]" );
        LUMEN_CHECK_TRUE( ScalarAt != FString::npos );
        LUMEN_CHECK_TRUE( TableAt != FString::npos );
        LUMEN_CHECK_TRUE( ScalarAt < TableAt );
    }

    LUMEN_TEST( ParserTOML_Write, NullMembersAreOmitted )
    {
        FParserValue Root = FParserValue::MakeObject();
        Root.Append( "Kept", FParserValue::MakeInteger( 1ULL, false ) );
        Root.Append( "Dropped", FParserValue::MakeNull() );

        const FString Written = WriteTOML( Root );
        LUMEN_CHECK_TRUE( Written.find( "Kept" ) != FString::npos );
        LUMEN_CHECK_TRUE( Written.find( "Dropped" ) == FString::npos );
    }

    LUMEN_TEST( ParserTOML_RoundTrip, ObjectsInsideArraysBecomeInlineTables )
    {
        const auto Doc = ReadTOML( "Servers = [ { Name = \"a\", Port = 1 }, { Name = \"b\", Port = 2 } ]\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        const auto Reparsed = ReadTOML( WriteTOML( *Doc ) );
        LUMEN_CHECK_HAS_VALUE( Reparsed );
        LUMEN_CHECK_EQ( CanonicalJSON( *Reparsed ), CanonicalJSON( *Doc ) );
    }

    LUMEN_TEST( ParserTOML_RoundTrip, FullDocument )
    {
        const auto Doc = ReadTOML( "Title = \"Lumen\"\nScale = 1.5\nFlags = [ 1, 2 ]\n\n[Window]\n"
                                   "Width = 1280\nFullscreen = false\n\n[Backend]\nName = 'Vulkan'\n" );
        LUMEN_CHECK_HAS_VALUE( Doc );

        const auto Reparsed = ReadTOML( WriteTOML( *Doc ) );
        LUMEN_CHECK_HAS_VALUE( Reparsed );
        LUMEN_CHECK_EQ( CanonicalJSON( *Reparsed ), CanonicalJSON( *Doc ) );
    }

} // namespace

} // namespace Lumen

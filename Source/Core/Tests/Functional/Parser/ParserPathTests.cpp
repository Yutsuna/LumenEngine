/**
 * @file ParserPathTests.cpp
 * @brief Unit tests for dotted paths and "Key=Value" assignments.
 */

#include <Parser/ParserPath.hpp>
#include <Tests/UnitTest.hpp>

/**
 * Private
 */

namespace Lumen
{

namespace
{

    using namespace Parser;

    [[nodiscard]] FParserValue MakeWindowDocument () noexcept
    {
        const FStringView Tokens[] = { "Window.Position.X=10", "Window.Width=1280" };
        return ReadAssignments( Tokens ).ValueOr( FParserValue::MakeNull() );
    }

    LUMEN_TEST( ParserPath_Find, ReturnsNestedNode )
    {
        const FParserValue Document = MakeWindowDocument();
        const FParserValue *Node    = FindPath( Document, "Window.Position.X" );

        LUMEN_CHECK_TRUE( Node != nullptr );
        LUMEN_CHECK_EQ( Node->Text, "10" );
        LUMEN_CHECK_EQ( FindPath( Document, "Window" )->Kind, EValueKind::Object );
    }

    LUMEN_TEST( ParserPath_Find, ReturnsNullWhenAbsentOrMalformed )
    {
        const FParserValue Document = MakeWindowDocument();

        LUMEN_CHECK_TRUE( FindPath( Document, "Window.Height" ) == nullptr );
        LUMEN_CHECK_TRUE( FindPath( Document, "window.Width" ) == nullptr );
        LUMEN_CHECK_TRUE( FindPath( Document, "Window.Width.X" ) == nullptr );
        LUMEN_CHECK_TRUE( FindPath( Document, "" ) == nullptr );
        LUMEN_CHECK_TRUE( FindPath( Document, "Window." ) == nullptr );
        LUMEN_CHECK_TRUE( FindPath( Document, "Window..Width" ) == nullptr );
    }

    LUMEN_TEST( ParserPath_Assign, CreatesIntermediatesAndLastOneWins )
    {
        FParserValue Root = FParserValue::MakeObject();

        LUMEN_CHECK_HAS_VALUE( AssignPath( Root, "A.B.C", FParserValue::MakeBool( false ) ) );
        LUMEN_CHECK_HAS_VALUE( AssignPath( Root, "A.B.C", FParserValue::MakeInteger( 7U, false ) ) );

        const FParserValue *Node = FindPath( Root, "A.B.C" );
        LUMEN_CHECK_TRUE( Node != nullptr );
        LUMEN_CHECK_EQ( Node->Kind, EValueKind::Integer );
        LUMEN_CHECK_EQ( Node->Magnitude, 7ULL );
        LUMEN_CHECK_EQ( FindPath( Root, "A.B" )->Keys.size(), 1U );
    }

    LUMEN_TEST( ParserPath_AssignErrors, EmptySegmentLeavesRootUntouched )
    {
        FParserValue Root = FParserValue::MakeObject();

        for ( const FStringView Path : { FStringView( "" ), FStringView( ".A" ), FStringView( "A." ), FStringView( "A..B" ) } )
        {
            const auto Result = AssignPath( Root, Path, FParserValue::MakeNull() );
            LUMEN_CHECK_HAS_ERROR( Result );
            LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
        }
        LUMEN_CHECK_TRUE( Root.Keys.empty() );
    }

    LUMEN_TEST( ParserPath_AssignErrors, CannotCrossNonObject )
    {
        FParserValue Root = FParserValue::MakeObject();
        LUMEN_CHECK_HAS_VALUE( AssignPath( Root, "A.B", FParserValue::MakeBool( true ) ) );

        const auto Nested = AssignPath( Root, "A.B.C.D", FParserValue::MakeNull() );
        LUMEN_CHECK_HAS_ERROR( Nested );
        LUMEN_CHECK_EQ( Nested.Error().Code, EParseErrorCode::TypeMismatch );
        LUMEN_CHECK_EQ( FindPath( Root, "A.B" )->Kind, EValueKind::Bool );

        FParserValue Scalar  = FParserValue::MakeBool( true );
        const auto AtTheRoot = AssignPath( Scalar, "A", FParserValue::MakeNull() );
        LUMEN_CHECK_HAS_ERROR( AtTheRoot );
        LUMEN_CHECK_EQ( AtTheRoot.Error().Code, EParseErrorCode::TypeMismatch );
    }

    LUMEN_TEST( ParserPath_ReadAssignments, SplitsOnFirstEqualsAndBareKeyMeansTrue )
    {
        const FStringView Tokens[] = { "Filter=a=b", "Verbose", "Title=" };
        const auto Document        = ReadAssignments( Tokens );
        LUMEN_CHECK_HAS_VALUE( Document );

        LUMEN_CHECK_EQ( Document->Find( "Filter" )->Text, "a=b" );
        LUMEN_CHECK_EQ( Document->Find( "Verbose" )->Kind, EValueKind::String );
        LUMEN_CHECK_EQ( Document->Find( "Verbose" )->Text, "true" );
        LUMEN_CHECK_TRUE( Document->Find( "Title" )->Text.empty() );
    }

    LUMEN_TEST( ParserPath_ReadAssignments, NoTokensYieldsEmptyObject )
    {
        const auto Document = ReadAssignments( {} );
        LUMEN_CHECK_HAS_VALUE( Document );

        LUMEN_CHECK_EQ( Document->Kind, EValueKind::Object );
        LUMEN_CHECK_TRUE( Document->Keys.empty() );
    }

    LUMEN_TEST( ParserPath_ReadAssignmentErrors, EmptyKey )
    {
        const FStringView Tokens[] = { "=1" };
        const auto Result          = ReadAssignments( Tokens );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

} // namespace

} // namespace Lumen

/**
 * @file ParserValueTests.cpp
 * @brief Unit tests for the FParserValue document node.
 */

#include <Parser/ParserValue.hpp>
#include <Tests/UnitTest.hpp>

/**
 * Private
 */

namespace Lumen
{

namespace
{

    using namespace Parser;

    LUMEN_TEST( ParserValue_Factories, MakeNull )
    {
        const FParserValue Node = FParserValue::MakeNull( FParserLocation{ 1U, 2U } );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::Null );
        LUMEN_CHECK_EQ( Node.Location.Line, 1U );
        LUMEN_CHECK_EQ( Node.Location.Column, 2U );
    }

    LUMEN_TEST( ParserValue_Factories, MakeBool )
    {
        const FParserValue Node = FParserValue::MakeBool( true );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::Bool );
        LUMEN_CHECK_TRUE( Node.bBoolean );
    }

    LUMEN_TEST( ParserValue_Factories, MakeIntegerKeepsSignAndMagnitude )
    {
        const FParserValue Positive = FParserValue::MakeInteger( 42ULL, false );
        LUMEN_CHECK_EQ( Positive.Kind, EValueKind::Integer );
        LUMEN_CHECK_EQ( Positive.Magnitude, 42ULL );
        LUMEN_CHECK_FALSE( Positive.bNegative );

        const FParserValue Negative = FParserValue::MakeInteger( 9223372036854775808ULL, true );
        LUMEN_CHECK_EQ( Negative.Magnitude, 9223372036854775808ULL );
        LUMEN_CHECK_TRUE( Negative.bNegative );
    }

    LUMEN_TEST( ParserValue_Factories, MakeFloat )
    {
        const FParserValue Node = FParserValue::MakeFloat( 3.5 );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::Float );
        LUMEN_CHECK_EQ( Node.Real, 3.5 );
    }

    LUMEN_TEST( ParserValue_Factories, MakeStringAndText )
    {
        const FParserValue StringNode = FParserValue::MakeString( FString( "hello" ) );
        LUMEN_CHECK_EQ( StringNode.Kind, EValueKind::String );
        LUMEN_CHECK_EQ( StringNode.Text, "hello" );

        const FParserValue TextNode = FParserValue::MakeText( FString( "wide" ) );
        LUMEN_CHECK_EQ( TextNode.Kind, EValueKind::Text );
        LUMEN_CHECK_EQ( TextNode.Text, "wide" );
    }

    LUMEN_TEST( ParserValue_Factories, MakeArrayAndObjectAreEmpty )
    {
        const FParserValue Array  = FParserValue::MakeArray();
        const FParserValue Object = FParserValue::MakeObject();

        LUMEN_CHECK_EQ( Array.Kind, EValueKind::Array );
        LUMEN_CHECK_TRUE( Array.Items.empty() );
        LUMEN_CHECK_EQ( Object.Kind, EValueKind::Object );
        LUMEN_CHECK_TRUE( Object.Keys.empty() );
        LUMEN_CHECK_TRUE( Object.Items.empty() );
    }

    LUMEN_TEST( ParserValue_NoIndex, IsMaxUSize )
    {
        LUMEN_CHECK_EQ( FParserValue::NoIndex, static_cast<USize>( -1 ) );
    }

    LUMEN_TEST( ParserValue_Append, PreservesInsertionOrder )
    {
        FParserValue Object = FParserValue::MakeObject();
        Object.Append( "B", FParserValue::MakeInteger( 2ULL, false ) );
        Object.Append( "A", FParserValue::MakeInteger( 1ULL, false ) );

        LUMEN_CHECK_EQ( Object.Keys.size(), 2U );
        LUMEN_CHECK_EQ( Object.Items.size(), 2U );
        LUMEN_CHECK_EQ( Object.Keys[0], "B" );
        LUMEN_CHECK_EQ( Object.Keys[1], "A" );
        LUMEN_CHECK_EQ( Object.Items[0].Magnitude, 2ULL );
        LUMEN_CHECK_EQ( Object.Items[1].Magnitude, 1ULL );
    }

    LUMEN_TEST( ParserValue_IndexOf, FindsMemberByExactKey )
    {
        FParserValue Object = FParserValue::MakeObject();
        Object.Append( "Width", FParserValue::MakeInteger( 1280ULL, false ) );
        Object.Append( "Height", FParserValue::MakeInteger( 720ULL, false ) );

        LUMEN_CHECK_EQ( Object.IndexOf( "Width" ), 0U );
        LUMEN_CHECK_EQ( Object.IndexOf( "Height" ), 1U );
        LUMEN_CHECK_EQ( Object.IndexOf( "width" ), FParserValue::NoIndex );
        LUMEN_CHECK_EQ( Object.IndexOf( "Missing" ), FParserValue::NoIndex );
    }

    LUMEN_TEST( ParserValue_IndexOf, NonObjectHasNoMembers )
    {
        const FParserValue Scalar = FParserValue::MakeInteger( 1ULL, false );

        LUMEN_CHECK_EQ( Scalar.IndexOf( "Width" ), FParserValue::NoIndex );
        LUMEN_CHECK_FALSE( Scalar.HasKey( "Width" ) );
        LUMEN_CHECK_TRUE( Scalar.Find( "Width" ) == nullptr );
    }

    LUMEN_TEST( ParserValue_HasKey, ReflectsMembership )
    {
        FParserValue Object = FParserValue::MakeObject();
        Object.Append( "Title", FParserValue::MakeString( FString( "Lumen" ) ) );

        LUMEN_CHECK_TRUE( Object.HasKey( "Title" ) );
        LUMEN_CHECK_FALSE( Object.HasKey( "title" ) );
    }

    LUMEN_TEST( ParserValue_Find, ConstAndMutableOverloads )
    {
        FParserValue Object = FParserValue::MakeObject();
        Object.Append( "Width", FParserValue::MakeInteger( 1280ULL, false ) );

        FParserValue *Mutable = Object.Find( "Width" );
        LUMEN_CHECK_TRUE( Mutable != nullptr );
        Mutable->Magnitude = 1920ULL;

        const FParserValue &ConstObject = Object;
        const FParserValue *Found       = ConstObject.Find( "Width" );
        LUMEN_CHECK_TRUE( Found != nullptr );
        LUMEN_CHECK_EQ( Found->Magnitude, 1920ULL );
        LUMEN_CHECK_TRUE( ConstObject.Find( "Missing" ) == nullptr );
    }

} // namespace

} // namespace Lumen

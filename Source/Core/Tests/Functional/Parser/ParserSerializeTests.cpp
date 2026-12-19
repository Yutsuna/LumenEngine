/**
 * @file ParserSerializeTests.cpp
 * @brief Unit tests for reflection-driven serialization to FParserValue.
 */

#include <Parser/ParserPath.hpp>
#include <Parser/ParserSerialize.hpp>
#include <Tests/UnitTest.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Variant.hpp>

#include <source_location>
#include <variant>

/**
 * Private
 */

namespace Lumen
{

namespace
{

    using namespace Parser;

    /** NOLINTNEXTLINE */
    enum class ESerializeBackend : UInt8
    {
        OpenGL,
        Vulkan,
    };

    LUMEN_TEST( ParserSerialize_Scalars, Bool )
    {
        const FParserValue Node = Serialize( true );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::Bool );
        LUMEN_CHECK_TRUE( Node.bBoolean );
    }

    LUMEN_TEST( ParserSerialize_Scalars, SignedIntegerKeepsSignAndMagnitude )
    {
        const FParserValue Node = Serialize( Int64{ -9223372036854775807LL - 1 } );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::Integer );
        LUMEN_CHECK_EQ( Node.Magnitude, 9223372036854775808ULL );
        LUMEN_CHECK_TRUE( Node.bNegative );

        const FParserValue Positive = Serialize( Int32{ 42 } );
        LUMEN_CHECK_EQ( Positive.Magnitude, 42ULL );
        LUMEN_CHECK_FALSE( Positive.bNegative );
    }

    LUMEN_TEST( ParserSerialize_Scalars, UnsignedInteger )
    {
        const FParserValue Node = Serialize( UInt64{ 18446744073709551615ULL } );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::Integer );
        LUMEN_CHECK_EQ( Node.Magnitude, 18446744073709551615ULL );
        LUMEN_CHECK_FALSE( Node.bNegative );
    }

    LUMEN_TEST( ParserSerialize_Scalars, FloatingPoint )
    {
        const FParserValue Node = Serialize( Float32{ 2.5F } );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::Float );
        LUMEN_CHECK_EQ( Node.Real, 2.5 );
    }

    LUMEN_TEST( ParserSerialize_Scalars, String )
    {
        const FParserValue Node = Serialize( FString( "Lumen" ) );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::String );
        LUMEN_CHECK_EQ( Node.Text, "Lumen" );
    }

    LUMEN_TEST( ParserSerialize_Scalars, SourceLocationBecomesFileLineString )
    {
        const FParserValue Node = Serialize( std::source_location::current() );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::String );
        LUMEN_CHECK_TRUE( Node.Text.find( "ParserSerializeTests.cpp:" ) != FString::npos );
    }

    LUMEN_TEST( ParserSerialize_Scalars, MonostateBecomesNull )
    {
        const FParserValue Node = Serialize( std::monostate{} );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::Null );
    }

    LUMEN_TEST( ParserSerialize_Enum, KnownEnumeratorBecomesName )
    {
#if LUMEN_HAS_REFLECTION
        const FParserValue Node = Serialize( ESerializeBackend::Vulkan );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::String );
        LUMEN_CHECK_EQ( Node.Text, "Vulkan" );
#else
        LUMEN_CHECK_TRUE( true );
#endif
    }

    LUMEN_TEST( ParserSerialize_Enum, UnknownValueFallsBackToInteger )
    {
        // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange): deliberate out-of-range value
        const FParserValue Node = Serialize( static_cast<ESerializeBackend>( 99U ) );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::Integer );
        LUMEN_CHECK_EQ( Node.Magnitude, 99ULL );
    }

    LUMEN_TEST( ParserSerialize_Optional, EmptyBecomesNull )
    {
        const FParserValue Node = Serialize( TOptional<Int32>{} );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::Null );
    }

    LUMEN_TEST( ParserSerialize_Optional, EngagedSerializesInnerValue )
    {
        const FParserValue Node = Serialize( TOptional<Int32>( 7 ) );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::Integer );
        LUMEN_CHECK_EQ( Node.Magnitude, 7ULL );
    }

    LUMEN_TEST( ParserSerialize_Range, BecomesArray )
    {
        const FParserValue Node = Serialize( TVector<Int32>{ 1, 2, 3 } );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::Array );
        LUMEN_CHECK_EQ( Node.Items.size(), 3U );
        LUMEN_CHECK_EQ( Node.Items[0].Magnitude, 1ULL );
        LUMEN_CHECK_EQ( Node.Items[2].Magnitude, 3ULL );
    }

    LUMEN_TEST( ParserSerialize_Variant, MonostateBecomesNull )
    {
        const TVariant<std::monostate, Int32> Value;
        const FParserValue Node = Serialize( Value );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::Null );
    }

#if LUMEN_HAS_REFLECTION
    LUMEN_TEST( ParserSerialize_Variant, AlternativeBecomesTaggedObject )
    {
        const TVariant<std::monostate, Int32, FString> Value = Int32{ 42 };
        const FParserValue Node                              = Serialize( Value );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::Object );
        LUMEN_CHECK_TRUE( Node.HasKey( "Type" ) );
        LUMEN_CHECK_EQ( Node.Find( "Value" )->Magnitude, 42ULL );
    }

    /** NOLINTNEXTLINE */
    struct FSerializeInner
    {
        Int32 X = 10;
    };

    /** NOLINTNEXTLINE */
    struct FSerializeOuter
    {
        FString Title             = "Lumen";
        Int32 Width               = 1280;
        Bool bFullscreen          = false;
        FSerializeInner Inner     = {};
        TVector<Int32> Ports      = { 1, 2 };
        TOptional<Float32> Scale  = {};
        ESerializeBackend Backend = ESerializeBackend::Vulkan;
    };

    LUMEN_TEST( ParserSerialize_Reflected, ObjectInDeclarationOrder )
    {
        const FParserValue Node = Serialize( FSerializeOuter{} );

        LUMEN_CHECK_EQ( Node.Kind, EValueKind::Object );
        LUMEN_CHECK_EQ( Node.Keys.size(), 7U );
        LUMEN_CHECK_EQ( Node.Keys[0], "Title" );
        LUMEN_CHECK_EQ( Node.Keys[1], "Width" );
        LUMEN_CHECK_EQ( Node.Keys[2], "bFullscreen" );
        LUMEN_CHECK_EQ( Node.Keys[3], "Inner" );
        LUMEN_CHECK_EQ( Node.Keys[4], "Ports" );
        LUMEN_CHECK_EQ( Node.Keys[5], "Scale" );
        LUMEN_CHECK_EQ( Node.Keys[6], "Backend" );

        const FParserValue *InnerX = FindPath( Node, "Inner.X" );
        LUMEN_CHECK_TRUE( InnerX != nullptr );
        LUMEN_CHECK_EQ( InnerX->Magnitude, 10ULL );
        LUMEN_CHECK_EQ( Node.Find( "Scale" )->Kind, EValueKind::Null );
        LUMEN_CHECK_EQ( Node.Find( "Backend" )->Text, "Vulkan" );
    }
#endif

} // namespace

} // namespace Lumen

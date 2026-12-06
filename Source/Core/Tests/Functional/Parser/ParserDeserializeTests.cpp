/**
 * @file ParserDeserializeTests.cpp
 * @brief Unit tests for reflection-driven deserialization from FParserValue.
 */

#include <Parser/ParserDeserialize.hpp>
#include <Tests/UnitTest.hpp>

#include <Parser/ParserJSON.hpp>
#include <Parser/ParserSerialize.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Variant.hpp>

#include <variant>

/**
 * Private
 */

namespace Lumen
{

#if LUMEN_HAS_REFLECTION

namespace
{

    using namespace Parser;

    /** NOLINTNEXTLINE */
    enum class ETestBackend : UInt8
    {
        OpenGL,
        Vulkan,
        Metal,
    };

    /** NOLINTNEXTLINE */
    enum class ETestFlags : UInt8
    {
        None = 0U,
        A    = 1U,
        B    = 2U,
        C    = 4U,
    };

    /** NOLINTNEXTLINE */
    struct FWindowConfig
    {
        FString Title    = "Lumen";
        Int32 Width      = 1280;
        Int32 Height     = 720;
        Bool bFullscreen = false;
    };

    /** NOLINTNEXTLINE */
    struct FEngineConfig
    {
        FWindowConfig Window     = {};
        ETestBackend Backend     = ETestBackend::OpenGL;
        Float32 Scale            = 1.0F;
        TVector<Int32> Ports     = {};
        TOptional<Int32> Threads = {};
    };

    /** NOLINTNEXTLINE */
    struct FSmallIntConfig
    {
        Int8 Width = 0;
    };

    /** NOLINTNEXTLINE */
    struct FUnsignedIntConfig
    {
        UInt32 Width = 0U;
    };

    /** NOLINTNEXTLINE */
    struct FFlagsConfig
    {
        ETestFlags Flags = ETestFlags::None;
    };

    /** @brief Parses JSON that must succeed; the tests assert on the binding, not the reader. */
    [[nodiscard]] FParserValue ParseJSON ( const FStringView InText )
    {
        auto Result = ReadJSON( InText );
        LUMEN_CHECK_HAS_VALUE( Result );
        return std::move( *Result );
    }

    /**
     * Happy path
     */

    LUMEN_TEST( ParserDeserialize_Happy, ScalarFields )
    {
        const FParserValue Node = ParseJSON( R"({ "Title": "Engine", "Width": 1920, "Height": 1080, "bFullscreen": true })" );
        FWindowConfig Config;
        const auto Result = Deserialize( Node, Config );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( Config.Title, "Engine" );
        LUMEN_CHECK_EQ( Config.Width, 1920 );
        LUMEN_CHECK_EQ( Config.Height, 1080 );
        LUMEN_CHECK_TRUE( Config.bFullscreen );
    }

    LUMEN_TEST( ParserDeserialize_Happy, AbsentKeysKeepTheirValue )
    {
        const FParserValue Node = ParseJSON( R"({ "Width": 640 })" );
        FWindowConfig Config;
        const auto Result = Deserialize( Node, Config );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( Config.Width, 640 );
        LUMEN_CHECK_EQ( Config.Height, 720 );
        LUMEN_CHECK_EQ( Config.Title, "Lumen" );
        LUMEN_CHECK_FALSE( Config.bFullscreen );
    }

    LUMEN_TEST( ParserDeserialize_Happy, NestedStructArrayAndOptional )
    {
        const FParserValue Node =
            ParseJSON( R"({ "Window": { "Width": 800 }, "Scale": 2.5, "Ports": [ 1, 2, 3 ], "Threads": 8 })" );
        FEngineConfig Config;
        const auto Result = Deserialize( Node, Config );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( Config.Window.Width, 800 );
        LUMEN_CHECK_EQ( Config.Window.Height, 720 );
        LUMEN_CHECK_EQ( Config.Scale, 2.5F );
        LUMEN_CHECK_EQ( Config.Ports.size(), 3U );
        LUMEN_CHECK_EQ( Config.Ports[2], 3 );
        LUMEN_CHECK_TRUE( Config.Threads.HasValue() );
        LUMEN_CHECK_EQ( *Config.Threads, 8 );
    }

    LUMEN_TEST( ParserDeserialize_Happy, NullResetsOptional )
    {
        const FParserValue Node = ParseJSON( R"({ "Threads": null })" );
        FEngineConfig Config;
        Config.Threads.Emplace( 4 );
        const auto Result = Deserialize( Node, Config );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_FALSE( Config.Threads.HasValue() );
    }

    LUMEN_TEST( ParserDeserialize_Happy, IntegerNodeFeedsFloatField )
    {
        const FParserValue Node = ParseJSON( R"({ "Scale": 3 })" );
        FEngineConfig Config;
        const auto Result = Deserialize( Node, Config );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( Config.Scale, 3.0F );
    }

    /**
     * Keys and options
     */

    LUMEN_TEST( ParserDeserialize_Keys, UnknownKeyFailsByDefault )
    {
        const FParserValue Node = ParseJSON( R"({ "Widht": 1920 })" );
        FWindowConfig Config;
        const auto Result = Deserialize( Node, Config );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::UnknownKey );
        LUMEN_CHECK_EQ( Config.Width, 1280 );
    }

    LUMEN_TEST( ParserDeserialize_Keys, AllowUnknownKeysSkipsThem )
    {
        const FParserValue Node = ParseJSON( R"({ "Widht": 1920, "Width": 640 })" );
        FWindowConfig Config;
        const auto Result = Deserialize( Node, Config, FDeserializeOptions{ .bAllowUnknownKeys = true } );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( Config.Width, 640 );
    }

    LUMEN_TEST( ParserDeserialize_Keys, MatchingIsCaseInsensitiveByDefault )
    {
        const FParserValue Node = ParseJSON( R"({ "width": 640 })" );
        FWindowConfig Config;
        const auto Result = Deserialize( Node, Config );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( Config.Width, 640 );
    }

    LUMEN_TEST( ParserDeserialize_Keys, CaseSensitiveOptionRejectsWrongCase )
    {
        const FParserValue Node = ParseJSON( R"({ "width": 640 })" );
        FWindowConfig Config;
        FDeserializeOptions Options;
        Options.bNoCaseSensitive = false;
        const auto Result        = Deserialize( Node, Config, Options );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::UnknownKey );
        LUMEN_CHECK_EQ( Config.Width, 1280 );
    }

    /**
     * Errors
     */

    LUMEN_TEST( ParserDeserialize_Errors, TypeMismatchCarriesDottedPath )
    {
        const FParserValue Node = ParseJSON( R"({ "Window": { "Width": "abc" } })" );
        FEngineConfig Config;
        const auto Result = Deserialize( Node, Config );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::TypeMismatch );
        LUMEN_CHECK_EQ( Result.Error().Path, "Window.Width" );
        LUMEN_CHECK_TRUE( Result.Error().Location.Line != 0U );
    }

    LUMEN_TEST( ParserDeserialize_Errors, OutOfRangeInteger )
    {
        const FParserValue Node = ParseJSON( R"({ "Width": 300 })" );
        FSmallIntConfig Config;
        const auto Result = Deserialize( Node, Config );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::OutOfRange );
    }

    LUMEN_TEST( ParserDeserialize_Errors, NegativeIntoUnsigned )
    {
        const FParserValue Node = ParseJSON( R"({ "Width": -1 })" );
        FUnsignedIntConfig Config;
        const auto Result = Deserialize( Node, Config );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::OutOfRange );
    }

    LUMEN_TEST( ParserDeserialize_Errors, NonObjectIntoStruct )
    {
        const FParserValue Node = ParseJSON( "[ 1, 2 ]" );
        FWindowConfig Config;
        const auto Result = Deserialize( Node, Config );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::TypeMismatch );
    }

    LUMEN_TEST( ParserDeserialize_Errors, ArrayElementErrorCarriesIndexPath )
    {
        const FParserValue Node = ParseJSON( R"({ "Ports": [ 1, "bad" ] })" );
        FEngineConfig Config;
        const auto Result = Deserialize( Node, Config );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Path, "Ports[1]" );
    }

    /**
     * Enums
     */

    LUMEN_TEST( ParserDeserialize_Enum, NameQualifiedNameAndCase )
    {
        FEngineConfig Config;

        LUMEN_CHECK_HAS_VALUE( Deserialize( ParseJSON( R"({ "Backend": "Vulkan" })" ), Config ) );
        LUMEN_CHECK_EQ( Config.Backend, ETestBackend::Vulkan );

        LUMEN_CHECK_HAS_VALUE( Deserialize( ParseJSON( R"({ "Backend": "ETestBackend::Metal" })" ), Config ) );
        LUMEN_CHECK_EQ( Config.Backend, ETestBackend::Metal );

        LUMEN_CHECK_HAS_VALUE( Deserialize( ParseJSON( R"({ "Backend": "opengl" })" ), Config ) );
        LUMEN_CHECK_EQ( Config.Backend, ETestBackend::OpenGL );
    }

    LUMEN_TEST( ParserDeserialize_Enum, IntegerNodeSetsUnderlyingValue )
    {
        FEngineConfig Config;
        const auto Result = Deserialize( ParseJSON( R"({ "Backend": 2 })" ), Config );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( Config.Backend, ETestBackend::Metal );
    }

    LUMEN_TEST( ParserDeserialize_Enum, UnknownEnumeratorFails )
    {
        FEngineConfig Config;
        const auto Result = Deserialize( ParseJSON( R"({ "Backend": "DirectX" })" ), Config );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::InvalidEnumerator );
    }

    LUMEN_TEST( ParserDeserialize_Enum, FlagCombinations )
    {
        FFlagsConfig Config;
        LUMEN_CHECK_HAS_VALUE( Deserialize( ParseJSON( R"({ "Flags": "A|B" })" ), Config ) );
        LUMEN_CHECK_EQ( static_cast<UInt8>( Config.Flags ), 3U );

        LUMEN_CHECK_HAS_VALUE( Deserialize( ParseJSON( R"({ "Flags": "ETestFlags::A|C" })" ), Config ) );
        LUMEN_CHECK_EQ( static_cast<UInt8>( Config.Flags ), 5U );
    }

    /**
     * String coercion
     */

    LUMEN_TEST( ParserDeserialize_Coercion, DisabledByDefault )
    {
        const FParserValue Node = ParseJSON( R"({ "Width": "640" })" );
        FWindowConfig Config;
        const auto Result = Deserialize( Node, Config );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::TypeMismatch );
    }

    LUMEN_TEST( ParserDeserialize_Coercion, StringsFeedScalarFields )
    {
        const FParserValue Node =
            ParseJSON( R"({ "Window": { "Width": "640", "bFullscreen": "1" }, "Scale": "2.5", "Backend": "7" })" );
        FEngineConfig Config;
        FDeserializeOptions Options;
        Options.bCoerceStrings = true;
        const auto Result      = Deserialize( Node, Config, Options );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( Config.Window.Width, 640 );
        LUMEN_CHECK_TRUE( Config.Window.bFullscreen );
        LUMEN_CHECK_EQ( Config.Scale, 2.5F );
        LUMEN_CHECK_EQ( static_cast<UInt8>( Config.Backend ), 7U );
    }

    LUMEN_TEST( ParserDeserialize_Coercion, InvalidCoercedStringFails )
    {
        const FParserValue Node = ParseJSON( R"({ "Width": "not-a-number" })" );
        FWindowConfig Config;
        FDeserializeOptions Options;
        Options.bCoerceStrings = true;
        const auto Result      = Deserialize( Node, Config, Options );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::TypeMismatch );
    }

    /**
     * Variants
     */

    LUMEN_TEST( ParserDeserialize_Variant, SerializeRoundTrip )
    {
        using FTestVariant = TVariant<std::monostate, Int32, FString>;

        for ( const FTestVariant &Source : { FTestVariant( Int32{ 42 } ), FTestVariant( FString( "hello" ) ) } )
        {
            const FParserValue Node = Serialize( Source );
            FTestVariant Target;
            const auto Result = Deserialize( Node, Target );

            LUMEN_CHECK_HAS_VALUE( Result );
            LUMEN_CHECK_TRUE( Target.index() == Source.index() );
        }

        FTestVariant Number = Int32{ 42 };
        const auto Reparsed = Deserialize( Serialize( Number ), Number );
        LUMEN_CHECK_HAS_VALUE( Reparsed );
        LUMEN_CHECK_EQ( std::get<Int32>( Number ), 42 );
    }

    LUMEN_TEST( ParserDeserialize_Variant, NullSelectsMonostate )
    {
        using FTestVariant = TVariant<std::monostate, Int32>;

        FTestVariant Value = Int32{ 1 };
        const auto Result  = Deserialize( FParserValue::MakeNull(), Value );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_TRUE( std::holds_alternative<std::monostate>( Value ) );
    }

    LUMEN_TEST( ParserDeserialize_Variant, UnknownTagFails )
    {
        using FTestVariant = TVariant<std::monostate, Int32>;

        const FParserValue Node = ParseJSON( R"({ "Type": "FString", "Value": 1 })" );
        FTestVariant Value;
        const auto Result = Deserialize( Node, Value );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::TypeMismatch );
    }

} // namespace

#endif

} // namespace Lumen

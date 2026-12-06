/**
 * @file ParserFacadeTests.cpp
 * @brief Unit tests for the high-level Parser facade (From*, BuildCommandLineHelp).
 */

#include <Parser/Parser.hpp>
#include <Tests/UnitTest.hpp>

#include <Filesystem/MemoryFileSystem.hpp>

#include <Templates/Optional.hpp>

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
    enum class EFacadeBackend : UInt8
    {
        OpenGL,
        Vulkan,
    };

    /** NOLINTNEXTLINE */
    struct FFacadeWindow
    {
        FString Title    = "Lumen";
        Int32 Width      = 1280;
        Bool bFullscreen = false;
    };

    /** NOLINTNEXTLINE */
    struct FFacadeConfig
    {
        FFacadeWindow Window   = {};
        EFacadeBackend Backend = EFacadeBackend::OpenGL;
        Float32 Scale          = 1.0F;
    };

    LUMEN_TEST( ParserFacade_FromJSON, OverlaysOntoTarget )
    {
        FFacadeConfig Config;
        const auto Result = FromJSON( R"({ "Window": { "Width": 1920 }, "Backend": "Vulkan" } )", Config );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( Config.Window.Width, 1920 );
        LUMEN_CHECK_EQ( Config.Window.Title, "Lumen" );
        LUMEN_CHECK_EQ( Config.Backend, EFacadeBackend::Vulkan );
    }

    LUMEN_TEST( ParserFacade_FromJSON, ParseErrorIsForwarded )
    {
        FFacadeConfig Config;
        const auto Result = FromJSON( "{ broken", Config );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::SyntaxError );
    }

    LUMEN_TEST( ParserFacade_FromTOML, OverlaysOntoTarget )
    {
        FFacadeConfig Config;
        const auto Result = FromTOML( "Scale = 2.5\n\n[Window]\nWidth = 640\n", Config );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( Config.Scale, 2.5F );
        LUMEN_CHECK_EQ( Config.Window.Width, 640 );
    }

    LUMEN_TEST( ParserFacade_FromYAML, OverlaysOntoTarget )
    {
        FFacadeConfig Config;
        const auto Result = FromYAML( "Window:\n  bFullscreen: true\nBackend: Vulkan\n", Config );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_TRUE( Config.Window.bFullscreen );
        LUMEN_CHECK_EQ( Config.Backend, EFacadeBackend::Vulkan );
    }

    LUMEN_TEST( ParserFacade_FromCommandLine, CoercesStringsIntoFields )
    {
        const AnsiChar *Argv[] = { "app", "--Window.Width=2560", "--Scale=0.5", "--Backend=Vulkan" };
        FFacadeConfig Config;
        const auto Result = FromCommandLine( 4, Argv, Config );

        LUMEN_CHECK_HAS_VALUE( Result );
        LUMEN_CHECK_EQ( Config.Window.Width, 2560 );
        LUMEN_CHECK_EQ( Config.Scale, 0.5F );
        LUMEN_CHECK_EQ( Config.Backend, EFacadeBackend::Vulkan );
    }

    LUMEN_TEST( ParserFacade_FromCommandLine, FailureIsTaggedWithCommandLineSource )
    {
        const AnsiChar *Argv[] = { "app", "--Window.Width=abc" };
        FFacadeConfig Config;
        const auto Result = FromCommandLine( 2, Argv, Config );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Source, "<Command Line>" );
    }

    /**
     * FromFile
     */

    LUMEN_TEST( ParserFacade_FromFile, DispatchesOnExtensionCaseInsensitively )
    {
        Filesystem::FMemoryFileSystem FileSystem;
        LUMEN_CHECK_HAS_VALUE( FileSystem.AddFile( "config.JSON", R"({ "Window": { "Width": 111 } })" ) );
        LUMEN_CHECK_HAS_VALUE( FileSystem.AddFile( "config.toml", "[Window]\nWidth = 222\n" ) );
        LUMEN_CHECK_HAS_VALUE( FileSystem.AddFile( "config.yaml", "Window:\n  Width: 333\n" ) );
        LUMEN_CHECK_HAS_VALUE( FileSystem.AddFile( "config.yml", "Window:\n  Width: 444\n" ) );

        FFacadeConfig Config;
        LUMEN_CHECK_HAS_VALUE( FromFile( FileSystem, Filesystem::FPath( "config.JSON" ), Config ) );
        LUMEN_CHECK_EQ( Config.Window.Width, 111 );

        LUMEN_CHECK_HAS_VALUE( FromFile( FileSystem, Filesystem::FPath( "config.toml" ), Config ) );
        LUMEN_CHECK_EQ( Config.Window.Width, 222 );

        LUMEN_CHECK_HAS_VALUE( FromFile( FileSystem, Filesystem::FPath( "config.yaml" ), Config ) );
        LUMEN_CHECK_EQ( Config.Window.Width, 333 );

        LUMEN_CHECK_HAS_VALUE( FromFile( FileSystem, Filesystem::FPath( "config.yml" ), Config ) );
        LUMEN_CHECK_EQ( Config.Window.Width, 444 );
    }

    LUMEN_TEST( ParserFacade_FromFile, MissingFileIsAnIoError )
    {
        Filesystem::FMemoryFileSystem FileSystem;
        FFacadeConfig Config;
        const auto Result = FromFile( FileSystem, Filesystem::FPath( "missing.json" ), Config );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::Io );
    }

    LUMEN_TEST( ParserFacade_FromFile, UnknownExtensionIsUnsupported )
    {
        Filesystem::FMemoryFileSystem FileSystem;
        LUMEN_CHECK_HAS_VALUE( FileSystem.AddFile( "config.ini", "Width=1\n" ) );

        FFacadeConfig Config;
        const auto Result = FromFile( FileSystem, Filesystem::FPath( "config.ini" ), Config );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, EParseErrorCode::UnsupportedFormat );
        LUMEN_CHECK_EQ( Result.Error().Source, "config.ini" );
    }

    LUMEN_TEST( ParserFacade_FromFile, ParseErrorIsTaggedWithFileSource )
    {
        Filesystem::FMemoryFileSystem FileSystem;
        LUMEN_CHECK_HAS_VALUE( FileSystem.AddFile( "config.json", "{ broken" ) );

        FFacadeConfig Config;
        const auto Result = FromFile( FileSystem, Filesystem::FPath( "config.json" ), Config );

        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Source, "config.json" );
    }

    /**
     * BuildCommandLineHelp
     */

    LUMEN_TEST( ParserFacade_BuildCommandLineHelp, ListsLeafFieldsWithDefaults )
    {
        const FString Help = BuildCommandLineHelp( FFacadeConfig{} );

        LUMEN_CHECK_TRUE( Help.find( "--Window.Title" ) != FString::npos );
        LUMEN_CHECK_TRUE( Help.find( "--Window.Width" ) != FString::npos );
        LUMEN_CHECK_TRUE( Help.find( "1280" ) != FString::npos );
        LUMEN_CHECK_TRUE( Help.find( "--Backend" ) != FString::npos );
        LUMEN_CHECK_TRUE( Help.find( "--Scale" ) != FString::npos );
    }

} // namespace

#endif

} // namespace Lumen

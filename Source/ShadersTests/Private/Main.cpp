/**
 * @file Main.cpp
 * @brief Build-time validator of one forward-pass shader program, or of the engine raster shader set.
 */

#include <Core/CoreDefinitions.hpp>

#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>

#include <Logging/Logger.hpp>
#include <Parser/Parser.hpp>

#include <ShaderCompiler/ShaderCompiler.hpp>
#include <ShaderCompiler/ShaderProgramLoader.hpp>

#include <String/String.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Unexpected.hpp>

#include <new>

LUMEN_LOG_DEFINE_CATEGORY( LogShaderTest, "ShadersTests" );

/**
 * Private
 */

namespace
{

/** @brief Command-line arguments of one cooking invocation. */
struct FShaderTestsArgs final
{
    Lumen::FString ForwardPath;
    Lumen::FString ProgramName;
    Lumen::FString VertexPath;
    Lumen::FString PixelPath;
    Lumen::FString RasterRoot; /**< Packaged shader tree; validates the engine raster set instead of one forward program. */
    Lumen::FString StampPath;
};

/* */

/** @brief Logs one compile failure with its located diagnostics. */
void LogCompileFailure ( const Lumen::FShaderCompileError &InError ) noexcept
{
    LUMEN_LOG_ERROR( LogShaderTest, "{}", InError.Message );
    for ( const Lumen::FShaderDiagnostic &Diagnostic : InError.Diagnostics )
    {
        LUMEN_LOG_ERROR( LogShaderTest, "{}({}): {}", Diagnostic.SourceFile, Diagnostic.Line, Diagnostic.Message );
    }
}

/* */

/**
 * @enum EShaderTestsArgError
 * @brief Failure category of ParseShaderTestsArgs.
 */
enum class EShaderTestsArgError : Lumen::UInt8
{
    InvalidArgument,
    OutOfMemory,
    HelpRequested,
};

using TShaderTestsArgsResult = Lumen::TExpected<FShaderTestsArgs, EShaderTestsArgError>;

/* */

void LogShaderTestsHelp ( const Lumen::AnsiChar *const InProgram ) noexcept
{
    LUMEN_LOG_DISPLAY( LogShaderTest, "Usage: {} [--Field=Value ...] (bare --Flag means true)\n",
                       ( InProgram != nullptr ) ? InProgram : "ShadersTests" );
    LUMEN_LOG_DISPLAY( LogShaderTest, "Parameters:\n{}", Lumen::Parser::BuildCommandLineHelp( FShaderTestsArgs{} ) );
}

/* */

/** @brief Parses the cooking options bound by reflection onto FShaderTestsArgs; handles --help / -h. */
TShaderTestsArgsResult ParseShaderTestsArgs ( const Lumen::Int32 Argc, const Lumen::AnsiChar *Argv[] ) noexcept
{
    try
    {
        for ( Lumen::Int32 Index = 1; Index < Argc; ++Index )
        {
            const Lumen::FStringView Argument =
                ( Argv[Index] != nullptr ) ? Lumen::FStringView( Argv[Index] ) : Lumen::FStringView();
            if ( Argument == "--help" or Argument == "-h" )
            {
                LogShaderTestsHelp( Argc > 0 ? Argv[0] : nullptr );
                return Lumen::MakeUnexpected( EShaderTestsArgError::HelpRequested );
            }
        }

        FShaderTestsArgs Args;
        const Lumen::Parser::TParseResult<void> Parsed = Lumen::Parser::FromCommandLine( Argc, Argv, Args );
        if ( not Parsed )
        {
            LUMEN_LOG_ERROR( LogShaderTest, "{}", Parsed.Error().ToString() );
            return Lumen::MakeUnexpected( EShaderTestsArgError::InvalidArgument );
        }

        const Lumen::Bool bForwardComplete = not Args.ForwardPath.empty() and not Args.ProgramName.empty() and
                                             not Args.VertexPath.empty() and not Args.PixelPath.empty();
        if ( Args.StampPath.empty() or ( Args.RasterRoot.empty() and not bForwardComplete ) )
        {
            LUMEN_LOG_ERROR( LogShaderTest, "--StampPath is required, with either --RasterRoot or all of --ForwardPath, "
                                            "--ProgramName, --VertexPath and --PixelPath" );
            return Lumen::MakeUnexpected( EShaderTestsArgError::InvalidArgument );
        }
        return Args;
    }
    catch ( const std::bad_alloc & )
    {
        LUMEN_LOG_ERROR( LogShaderTest, "out of memory while parsing the command line" );
        return Lumen::MakeUnexpected( EShaderTestsArgError::OutOfMemory );
    }
}

/* */

/** @brief Builds one stage compile input with the engine header as a virtual include. */
Lumen::FShaderCompileInput MakeStageInput ( const Lumen::FString &InPath,
                                            const Lumen::ERenderShaderStage InStage,
                                            const Lumen::FString &InForwardText ) noexcept
{
    Lumen::FShaderCompileInput Input;
    Input.VirtualSourceFile = InPath;
    Input.Stage             = InStage;
    Input.EntryPoint        = "main";
    Input.Environment.VirtualIncludes.insert_or_assign( "Lumen/Forward.glsl", InForwardText );
    return Input;
}

/* */

/** @brief Records that InSubject was validated. */
[[nodiscard]] Lumen::Bool WriteStamp ( const Lumen::FString &InStampPath, const Lumen::FString &InSubject ) noexcept
{
    Lumen::FString Stamp = InSubject;
    Stamp += '\n';
    const Lumen::TExpected<void, Lumen::Filesystem::EFileError> Written =
        Lumen::Filesystem::FFile::WriteAllText( Lumen::Filesystem::FPath( InStampPath ), Stamp );
    if ( not Written ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LogShaderTest, "Cannot write the cooking stamp '{}'.", InStampPath );
        return false;
    }
    return true;
}

/* */

/** @brief Loads the engine raster set as a session does, from the packaged tree. */
[[nodiscard]] Lumen::Int32 CookRasterSet ( const FShaderTestsArgs &InArgs ) noexcept
{
    Lumen::FShaderProgramLoaderConfig Config;
    Config.SearchRoots = { InArgs.RasterRoot };
    Lumen::FShaderProgramLoader Loader( std::move( Config ) );
    Lumen::FRasterProgramDesc Program;
    Program.Name                         = "Raster";
    Lumen::FRasterShaderSetResult Loaded = Loader.LoadRasterShaderSet( Program );
    if ( not Loaded ) [[unlikely]]
    {
        LogCompileFailure( std::move( Loaded ).Error() );
        return LUMEN_EXIT_FAILURE;
    }
    if ( not WriteStamp( InArgs.StampPath, Program.Name ) ) [[unlikely]]
    {
        return LUMEN_EXIT_FAILURE;
    }
    LUMEN_LOG_DISPLAY( LogShaderTest, "The engine raster shader set satisfies its contracts." );
    return LUMEN_EXIT_SUCCESS;
}

} // namespace

/**
 * Public
 */

Lumen::Int32 main ( const Lumen::Int32 Argc, const Lumen::AnsiChar *Argv[] )
{
    struct FGuardedScope final
    {
        constexpr FGuardedScope () noexcept
        {
            Lumen::FLogger::GetInstance().Initialize();
        };
        ~FGuardedScope () noexcept
        {
            Lumen::FLogger::GetInstance().Shutdown();
        }
    } GuardedScope{};

    const TShaderTestsArgsResult Parsed = ParseShaderTestsArgs( Argc, Argv );
    if ( not Parsed ) [[unlikely]]
    {
        return ( Parsed.Error() == EShaderTestsArgError::HelpRequested ) ? LUMEN_EXIT_SUCCESS : LUMEN_EXIT_FAILURE;
    }
    const FShaderTestsArgs &Args = *Parsed;
    if ( not Args.RasterRoot.empty() )
    {
        return CookRasterSet( Args );
    }

    const Lumen::TExpected<Lumen::FString, Lumen::Filesystem::EFileError> ForwardText =
        Lumen::Filesystem::FFile::ReadAllText( Lumen::Filesystem::FPath( Args.ForwardPath ) );
    if ( not ForwardText ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LogShaderTest, "Cannot read the engine shader header '{}'.", Args.ForwardPath );
        return LUMEN_EXIT_FAILURE;
    }

    Lumen::FShaderCompiler Compiler;
    const Lumen::FShaderCompileResult Vertex =
        Compiler.Compile( MakeStageInput( Args.VertexPath, Lumen::ERenderShaderStage::Vertex, *ForwardText ) );
    if ( not Vertex ) [[unlikely]]
    {
        LogCompileFailure( std::move( Vertex ).Error() );
        return LUMEN_EXIT_FAILURE;
    }
    const Lumen::FShaderCompileResult Pixel =
        Compiler.Compile( MakeStageInput( Args.PixelPath, Lumen::ERenderShaderStage::Pixel, *ForwardText ) );
    if ( not Pixel ) [[unlikely]]
    {
        LogCompileFailure( std::move( Pixel ).Error() );
        return LUMEN_EXIT_FAILURE;
    }

    const Lumen::FShaderCompileStatus Validation = Lumen::ValidateForwardShaderProgram( Args.ProgramName, **Vertex, **Pixel );
    if ( not Validation ) [[unlikely]]
    {
        LogCompileFailure( std::move( Validation ).Error() );
        return LUMEN_EXIT_FAILURE;
    }

    if ( not WriteStamp( Args.StampPath, Args.ProgramName ) ) [[unlikely]]
    {
        return LUMEN_EXIT_FAILURE;
    }

    LUMEN_LOG_DISPLAY( LogShaderTest, "Shader program '{}' satisfies the forward interface.", Args.ProgramName );
    return LUMEN_EXIT_SUCCESS;
}

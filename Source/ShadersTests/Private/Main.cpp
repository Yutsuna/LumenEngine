/**
 * @file Main.cpp
 * @brief Build-time validator of one forward-pass shader program.
 */

#include <Core/CoreDefinitions.hpp>

#include <Filesystem/File.hpp>
#include <Filesystem/Path.hpp>

#include <Logging/Logger.hpp>

#include <ShaderCompiler/ShaderCompiler.hpp>
#include <ShaderCompiler/ShaderProgramLoader.hpp>

#include <String/String.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

LUMEN_LOG_DEFINE_CATEGORY( LogShaderTest, "ShadersTests" );

/**
 * Private
 */

namespace
{

/** @brief Command-line arguments of one cooking invocation. */
struct FCookerArgs final
{
    Lumen::FString ForwardPath;
    Lumen::FString ProgramName;
    Lumen::FString VertexPath;
    Lumen::FString PixelPath;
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

/** @brief Parses `--forward <path> --name <name> --stamp <path> <vertex> <pixel>`. */
[[nodiscard]] Lumen::TOptional<FCookerArgs> ParseCookerArgs ( const Lumen::Int32 Argc, const Lumen::AnsiChar *Argv[] ) noexcept
{
    FCookerArgs Args;
    Lumen::TVector<Lumen::FString> Positional;
    for ( Lumen::Int32 Index = 1; Index < Argc; ++Index )
    {
        const Lumen::FStringView Argument( Argv[Index] );
        const auto TakeValue = [&Argc, &Argv, &Index] () noexcept -> Lumen::TOptional<Lumen::FStringView>
        {
            if ( Index + 1 >= Argc )
            {
                return {};
            }
            return Lumen::TOptional<Lumen::FStringView>( Lumen::FStringView( Argv[++Index] ) );
        };

        if ( Argument == "--forward" )
        {
            const Lumen::TOptional<Lumen::FStringView> Value = TakeValue();
            if ( not Value )
            {
                return {};
            }
            Args.ForwardPath = Lumen::FString( *Value );
        }
        else if ( Argument == "--name" )
        {
            const Lumen::TOptional<Lumen::FStringView> Value = TakeValue();
            if ( not Value )
            {
                return {};
            }
            Args.ProgramName = Lumen::FString( *Value );
        }
        else if ( Argument == "--stamp" )
        {
            const Lumen::TOptional<Lumen::FStringView> Value = TakeValue();
            if ( not Value )
            {
                return {};
            }
            Args.StampPath = Lumen::FString( *Value );
        }
        else if ( Argument.starts_with( "-" ) )
        {
            return {};
        }
        else
        {
            Positional.emplace_back( Argument );
        }
    }

    if ( Args.ForwardPath.empty() or Args.ProgramName.empty() or Args.StampPath.empty() or Positional.size() != 2ULL )
    {
        return {};
    }
    Args.VertexPath = std::move( Positional[0] );
    Args.PixelPath  = std::move( Positional[1] );
    return Lumen::TOptional<FCookerArgs>( std::move( Args ) );
}

/* */

/** @brief Builds one stage compile input with the engine header as a virtual include. */
[[nodiscard]] Lumen::FShaderCompileInput MakeStageInput ( const Lumen::FString &InPath,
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

    const Lumen::TOptional<FCookerArgs> Parsed = ParseCookerArgs( Argc, Argv );
    if ( not Parsed ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LogShaderTest, "Usage: ShadersTests --forward <Forward.glsl> --name <Program> "
                                        "--stamp <stamp> <vertex.vert> <pixel.frag>" );
        return LUMEN_EXIT_FAILURE;
    }
    const FCookerArgs &Args = *Parsed;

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

    Lumen::FString Stamp = Args.ProgramName;
    Stamp += "\n";
    const Lumen::TExpected<void, Lumen::Filesystem::EFileError> Written =
        Lumen::Filesystem::FFile::WriteAllText( Lumen::Filesystem::FPath( Args.StampPath ), Stamp );
    if ( not Written ) [[unlikely]]
    {
        LUMEN_LOG_ERROR( LogShaderTest, "Cannot write the cooking stamp '{}'.", Args.StampPath );
        return LUMEN_EXIT_FAILURE;
    }

    LUMEN_LOG_DISPLAY( LogShaderTest, "Shader program '{}' satisfies the forward interface.", Args.ProgramName );
    return LUMEN_EXIT_SUCCESS;
}

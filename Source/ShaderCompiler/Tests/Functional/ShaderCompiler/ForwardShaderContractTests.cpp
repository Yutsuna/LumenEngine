/**
 * @file ForwardShaderContractTests.cpp
 * @brief Functional tests for the Shaders module's Lumen/Forward.glsl contract.
 */

#include <Tests/UnitTest.hpp>

#include <Algo/Any.hpp>
#include <Filesystem/File.hpp>
#include <Filesystem/MemoryFileSystem.hpp>
#include <Filesystem/Path.hpp>
#include <Memory/SharedPtr.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <ShaderCompiler/ShaderCompiler.hpp>
#include <ShaderCompiler/ShaderProgramLoader.hpp>
#include <String/String.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace
{

    /**
     * INFO: Reads a shader source from the repository tree (the test working
     *       directory is the project root), so no GLSL text is duplicated here
     *       and the contract can never drift from the shipped files.
     */

    [[nodiscard]] FString ReadRepoShader ( const FStringView InRepoRelativePath )
    {
        const TExpected<FString, Filesystem::EFileError> Text =
            Filesystem::FFile::ReadAllText( Filesystem::FPath( InRepoRelativePath ) );
        LUMEN_CHECK( Text );
        return Text ? *Text : FString();
    }

    /* */

    [[nodiscard]] FShaderCompilerConfig MakeConfig ( const TSharedPtr<Filesystem::FMemoryFileSystem> &InFileSystem ) noexcept
    {
        FShaderCompilerConfig Config;
        Config.FileSystem = StaticCastSharedPtr<Filesystem::IFileSystem>( InFileSystem );
        return Config;
    }

    /* */

    [[nodiscard]] FString SourceText ( const FShaderCompileResult &InResult ) noexcept
    {
        return FString( reinterpret_cast<const AnsiChar *>( ( *InResult )->Code.data() ), ( *InResult )->Code.size() );
    }

} // namespace

/* */

LUMEN_TEST( ShaderCompiler, ForwardHeaderFlowsThroughVirtualInclude )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Triangle.vert", ReadRepoShader( "Examples/TriangleGame/Shaders/Triangle.vert" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );

    FShaderCompileInput Input;
    Input.VirtualSourceFile = "Triangle.vert";
    Input.Stage             = ERenderShaderStage::Vertex;
    Input.EntryPoint        = "main";
    Input.Flags |= EShaderCompileFlags::KeepPreprocessed;
    Input.Environment.VirtualIncludes.insert_or_assign( "Lumen/Forward.glsl",
                                                        ReadRepoShader( "Source/Shaders/Public/Lumen/Forward.glsl" ) );

    const FShaderCompileResult Result = Compiler.Compile( Input );
    LUMEN_CHECK( Result );
    if ( not Result )
    {
        return;
    }

    /**
     * INFO: Inline size and the exact std140 offsets the forward pass writes:
     *       View at 0, Projection at 64, World at 128 (RenderFrameContracts.hpp).
     */

    LUMEN_CHECK_EQ( ( *Result )->ResourceTable.InlineConstantBytes, 192U );
    const TOptional<FShaderParameterAllocation> View       = ( *Result )->ParameterMap.Find( "View" );
    const TOptional<FShaderParameterAllocation> Projection = ( *Result )->ParameterMap.Find( "Projection" );
    const TOptional<FShaderParameterAllocation> World      = ( *Result )->ParameterMap.Find( "World" );
    LUMEN_CHECK( View and Projection and World );
    if ( View and Projection and World )
    {
        LUMEN_CHECK_EQ( View->BufferIndex, 0U );
        LUMEN_CHECK_EQ( View->Offset, 0U );
        LUMEN_CHECK_EQ( Projection->Offset, 64U );
        LUMEN_CHECK_EQ( World->Offset, 128U );
    }

    /**
     * INFO: Virtual includes are excluded from the recorded dependencies, root only.
     */

    LUMEN_CHECK_EQ( ( *Result )->Dependencies.size(), 1U );

    /**
     * INFO: Expanded text carries the defines and no surviving #include, and no
     *       ignored-#version warning: the header is include-only by design, and
     *       re-adding a #version to it would trip this check.
     */

    const FString Source = SourceText( Result );
    LUMEN_CHECK( Source.find( "#define LUMEN_ATTRIB_POSITION 0" ) != FString::npos );
    LUMEN_CHECK( Source.find( "#define LUMEN_ATTRIB_COLOR" ) != FString::npos );
    LUMEN_CHECK( Source.find( "#include <Lumen/Forward.glsl>" ) == FString::npos );
    const Bool HasIgnoredVersion =
        Algo::AnyOf( ( *Result )->Diagnostics, [] ( const FShaderDiagnostic &InDiagnostic ) noexcept -> Bool
    {
        return InDiagnostic.Message.find( "Ignored #version" ) != FString::npos;
    } );
    LUMEN_CHECK( not HasIgnoredVersion );
}

/* */

LUMEN_TEST( ShaderCompiler, LoaderAcceptsRealForwardProgramFromSearchRoots )
{
    FShaderProgramLoaderConfig Config;
    Config.SearchRoots.push_back( "Examples/TriangleGame/Shaders" );
    Config.SearchRoots.push_back( "Source/Shaders/Public" );

    FShaderProgramLoader Loader( Config );
    const FShaderSetResult Loaded = Loader.LoadForwardPassShaderSet( "Triangle" );
    LUMEN_CHECK( Loaded );
    if ( Loaded )
    {
        LUMEN_CHECK_EQ( ( *Loaded )->InlineConstantBytes, FRenderShaderSet::ForwardPassInlineConstantBytes );
    }
}

/* */

LUMEN_TEST( ShaderCompiler, ForwardHeaderDoubleInclusionIsRejectedByReflection )
{
    /**
     * INFO: Characterization, not a contract wish: the expander emits both
     *       inclusions verbatim and reflection does not evaluate the header's
     *       #ifndef guard, so the block's members are reflected twice and the
     *       duplicate-member check rejects the compile. Shaders must include
     *       the header once per stage (the game does). If conditional
     *       evaluation ever reaches reflection, this test must flip to success.
     */

    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Lumen/Forward.glsl", ReadRepoShader( "Source/Shaders/Public/Lumen/Forward.glsl" ) );
    FileSystem->AddFile(
        "Double.vert",
        FString( "#version 460 core\n"
                 "#include <Lumen/Forward.glsl>\n"
                 "#include <Lumen/Forward.glsl>\n"
                 "layout( location = LUMEN_ATTRIB_POSITION ) in vec3 InPosition;\n"
                 "void main() { gl_Position = Frame.Projection * Frame.View * Frame.World * vec4( InPosition, 1.0 ); }\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );

    FShaderCompileInput Input;
    Input.VirtualSourceFile = "Double.vert";
    Input.Stage             = ERenderShaderStage::Vertex;
    Input.EntryPoint        = "main";

    const FShaderCompileResult Result = Compiler.Compile( Input );
    LUMEN_CHECK( not Result );
    if ( not Result )
    {
        LUMEN_CHECK_EQ( std::move( Result ).Error().Code, EShaderIssueCode::ReflectionFailed );
    }
}

/* */

LUMEN_TEST( ShaderCompiler, MissingForwardHeaderIsIncludeNotFound )
{
    auto FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    FileSystem->AddFile( "Triangle.vert", FString( "#version 460 core\n"
                                                   "#include <Lumen/Forward.glsl>\n"
                                                   "void main() { gl_Position = vec4( 1.0 ); }\n" ) );

    FShaderCompiler Compiler( MakeConfig( FileSystem ) );

    FShaderCompileInput Input;
    Input.VirtualSourceFile = "Triangle.vert";
    Input.Stage             = ERenderShaderStage::Vertex;
    Input.EntryPoint        = "main";

    const FShaderCompileResult Result = Compiler.Compile( Input );
    LUMEN_CHECK( not Result );
    if ( not Result )
    {
        LUMEN_CHECK_EQ( std::move( Result ).Error().Code, EShaderIssueCode::IncludeNotFound );
    }
}

} // namespace Lumen

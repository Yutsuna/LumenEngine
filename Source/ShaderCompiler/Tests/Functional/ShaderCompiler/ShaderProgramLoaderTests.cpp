/**
 * @file ShaderProgramLoaderTests.cpp
 * @brief Functional tests for the declarative shader program loader.
 */

#include <Tests/UnitTest.hpp>

#include <Algo/Any.hpp>
#include <Filesystem/MemoryFileSystem.hpp>
#include <Memory/SharedPtr.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <ShaderCompiler/ShaderProgramLoader.hpp>
#include <String/StringUtils.hpp>

namespace Lumen
{

namespace
{

    [[nodiscard]] TSharedPtr<Filesystem::FMemoryFileSystem> MakeFileSystem () noexcept
    {
        return MakeShared<Filesystem::FMemoryFileSystem>();
    }

    /* */

    [[nodiscard]] FShaderProgramLoaderConfig MakeLoaderConfig ( const TSharedPtr<Filesystem::FMemoryFileSystem> &InFileSystem,
                                                                const TVector<FString> &InRoots ) noexcept
    {
        FShaderProgramLoaderConfig Config;
        Config.Compiler.FileSystem = StaticCastSharedPtr<Filesystem::IFileSystem>( InFileSystem );
        Config.SearchRoots         = InRoots;
        return Config;
    }

    /* */

    /**
     * INFO: Vertex source whose LumenForward holds InMatrices mat4 members (64 bytes each);
     *       zero matrices omits the block entirely.
     */

    [[nodiscard]] FString MakeVertexSource ( const UInt32 InMatrices ) noexcept
    {
        FString Source = "#version 460 core\n";
        if ( InMatrices > 0U )
        {
            Source += "layout( std140, binding = 0 ) uniform LumenForward\n{\n";
            for ( UInt32 Index = 0U; Index < InMatrices; ++Index )
            {
                Source += "    mat4 Mat";
                Source += ToString( static_cast<UInt64>( Index ) );
                Source += ";\n";
            }
            Source += "} Constants;\n";
        }
        Source += "layout( location = 0 ) in vec3 InPosition;\n";
        Source += "void main() { gl_Position = vec4( InPosition, 1.0 ); }\n";
        return Source;
    }

    /* */

    [[nodiscard]] FString MakePixelSource ( const UInt32 InMatrices ) noexcept
    {
        FString Source = "#version 460 core\n";
        if ( InMatrices > 0U )
        {
            Source += "layout( std140, binding = 0 ) uniform LumenForward\n{\n";
            for ( UInt32 Index = 0U; Index < InMatrices; ++Index )
            {
                Source += "    mat4 Mat";
                Source += ToString( static_cast<UInt64>( Index ) );
                Source += ";\n";
            }
            Source += "} Constants;\n";
        }
        Source += "layout( location = 0 ) out vec4 OutColor;\n";
        Source += "void main() { OutColor = vec4( 1.0 ); }\n";
        return Source;
    }

    /* */

    void AddProgramFiles ( const TSharedPtr<Filesystem::FMemoryFileSystem> &InFileSystem,
                           const FStringView InDirectory,
                           const FStringView InProgramName,
                           const UInt32 InMatrices ) noexcept
    {
        FString VertexPath = FString( InDirectory );
        VertexPath += InProgramName;
        VertexPath += ".vert";
        FString PixelPath = FString( InDirectory );
        PixelPath += InProgramName;
        PixelPath += ".frag";
        InFileSystem->AddFile( VertexPath, MakeVertexSource( InMatrices ) );
        InFileSystem->AddFile( PixelPath, MakePixelSource( InMatrices ) );
    }

    /* */

    /**
     * INFO: Vertex source satisfying the forward interface: contracted members in one
     *       LumenForward block instanced as Frame, locations 0/1 attributes and the
     *       location 0 varying; matrices past the third are appended after World.
     */

    [[nodiscard]] FString MakeForwardVertexSource ( const UInt32 InMatrices ) noexcept
    {
        FString Source = "#version 460 core\n";
        Source += "layout( std140, binding = 0 ) uniform LumenForward\n{\n";
        for ( UInt32 Index = 0U; Index < InMatrices; ++Index )
        {
            Source += "    mat4 ";
            if ( Index == 0U )
            {
                Source += "View";
            }
            else if ( Index == 1U )
            {
                Source += "Projection";
            }
            else if ( Index == 2U )
            {
                Source += "World";
            }
            else
            {
                Source += "Extra";
                Source += ToString( static_cast<UInt64>( Index ) );
            }
            Source += ";\n";
        }
        Source += "} Frame;\n";
        Source += "layout( location = 0 ) in vec3 InPosition;\n";
        Source += "layout( location = 1 ) in vec3 InColor;\n";
        Source += "layout( location = 0 ) out vec3 Color;\n";
        Source += "void main() { gl_Position = Frame.World * vec4( InPosition, 1.0 ); }\n";
        return Source;
    }

    /* */

    void AddForwardProgramFiles ( const TSharedPtr<Filesystem::FMemoryFileSystem> &InFileSystem,
                                  const FStringView InDirectory,
                                  const FStringView InProgramName,
                                  const UInt32 InMatrices ) noexcept
    {
        FString VertexPath = FString( InDirectory );
        VertexPath += InProgramName;
        VertexPath += ".vert";
        FString PixelPath = FString( InDirectory );
        PixelPath += InProgramName;
        PixelPath += ".frag";
        InFileSystem->AddFile( VertexPath, MakeForwardVertexSource( InMatrices ) );
        InFileSystem->AddFile( PixelPath, MakePixelSource( InMatrices ) );
    }

    /* */

    [[nodiscard]] FString VertexText ( const FRenderShaderSet &InSet ) noexcept
    {
        return FString( reinterpret_cast<const AnsiChar *>( InSet.VertexBytecode.data() ), InSet.VertexBytecode.size() );
    }

    /* */

    [[nodiscard]] USize CountOccurrences ( const TVector<FString> &InValues, const FStringView InNeedle ) noexcept
    {
        USize Count = 0U;
        for ( const FString &Value : InValues )
        {
            if ( Value == InNeedle )
            {
                ++Count;
            }
        }
        return Count;
    }

} // namespace

LUMEN_TEST( ShaderProgramLoader, LoadsByNameConvention )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddForwardProgramFiles( FileSystem, "Shaders/", "Triangle", 3U );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Shaders" } ) );
    const FShaderSetResult Loaded = Loader.LoadForwardPassShaderSet( "Triangle" );
    LUMEN_CHECK( Loaded );
    if ( not Loaded ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( ( *Loaded )->Format, ERenderShaderFormat::Source );
    LUMEN_CHECK_EQ( ( *Loaded )->VertexEntryPoint, FString( "main" ) );
    LUMEN_CHECK_EQ( ( *Loaded )->PixelEntryPoint, FString( "main" ) );
    LUMEN_CHECK_EQ( ( *Loaded )->InlineConstantBytes, FRenderShaderSet::ForwardPassInlineConstantBytes );
    LUMEN_CHECK( not( *Loaded )->VertexBytecode.empty() );
    LUMEN_CHECK( not( *Loaded )->PixelBytecode.empty() );

    const TOptional<TSharedPtr<const FRenderShaderSet>> Found = Loader.FindShaderSet( "Triangle" );
    LUMEN_CHECK( Found.HasValue() );
    if ( Found )
    {
        LUMEN_CHECK( *Found == *Loaded );
    }
    LUMEN_CHECK_FALSE( Loader.FindShaderSet( "Unknown" ).HasValue() );

    const TOptional<TVector<FString>> Dependencies = Loader.FindDependencies( "Triangle" );
    LUMEN_CHECK( Dependencies.HasValue() );
    if ( Dependencies )
    {
        LUMEN_CHECK( Algo::AnyOf( *Dependencies, [] ( const FString &InDependency ) noexcept -> Bool
        {
            return InDependency.find( "Triangle.vert" ) != FString::npos;
        } ) );
        LUMEN_CHECK( Algo::AnyOf( *Dependencies, [] ( const FString &InDependency ) noexcept -> Bool
        {
            return InDependency.find( "Triangle.frag" ) != FString::npos;
        } ) );
    }
}

LUMEN_TEST( ShaderProgramLoader, ExplicitFilesBeatConvention )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddProgramFiles( FileSystem, "Shaders/", "Custom", 1U );
    AddProgramFiles( FileSystem, "Shaders/", "Other", 3U );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Shaders" } ) );
    const FShaderSetResult Loaded = Loader.LoadShaderSet( FShaderProgramDesc{ .Name               = "Other",
                                                                              .VertexSourceFile   = "Custom.vert",
                                                                              .PixelSourceFile    = "Custom.frag",
                                                                              .IncludeDirectories = {},
                                                                              .Defines            = {},
                                                                              .VirtualIncludes    = {} } );
    LUMEN_CHECK( Loaded );
    if ( not Loaded ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( ( *Loaded )->InlineConstantBytes, 64U );
}

LUMEN_TEST( ShaderProgramLoader, RootsTriedInOrder )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddProgramFiles( FileSystem, "First/", "Ordered", 1U );
    AddProgramFiles( FileSystem, "Second/", "Ordered", 3U );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "First", "Second" } ) );
    const FShaderSetResult Loaded = Loader.LoadShaderSet( "Ordered" );
    LUMEN_CHECK( Loaded );
    if ( not Loaded ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( ( *Loaded )->InlineConstantBytes, 64U );
}

LUMEN_TEST( ShaderProgramLoader, CrossRootIncludeAndDeduplicatedDependencies )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    FileSystem->AddFile( "Shared/common.glsl", FString( "vec4 Tint() { return vec4( 1.0 ); }\n" ) );
    FileSystem->AddFile( "Shaders/Cross.vert", FString( "#version 460 core\n#include \"common.glsl\"\n"
                                                        "layout( location = 0 ) in vec3 InPosition;\n"
                                                        "void main() { gl_Position = Tint(); }\n" ) );
    FileSystem->AddFile( "Shaders/Cross.frag", FString( "#version 460 core\n#include \"common.glsl\"\n"
                                                        "layout( location = 0 ) out vec4 OutColor;\n"
                                                        "void main() { OutColor = Tint(); }\n" ) );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Shaders", "Shared" } ) );
    const FShaderSetResult Loaded = Loader.LoadShaderSet( "Cross" );
    LUMEN_CHECK( Loaded );
    if ( not Loaded ) [[unlikely]]
    {
        return;
    }

    const TOptional<TVector<FString>> Dependencies = Loader.FindDependencies( "Cross" );
    LUMEN_CHECK( Dependencies.HasValue() );
    if ( Dependencies )
    {
        LUMEN_CHECK_EQ( CountOccurrences( *Dependencies, "Shared/common.glsl" ), 1U );
    }
}

LUMEN_TEST( ShaderProgramLoader, EnvironmentMergesConfigUnderProgram )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddForwardProgramFiles( FileSystem, "Shaders/", "Env", 3U );

    FShaderProgramLoaderConfig Config = MakeLoaderConfig( FileSystem, { "Shaders" } );
    Config.Environment.SetDefine( "SHARED_DEFINE", "from-config" );
    Config.Environment.SetDefine( "PROGRAM_DEFINE", "from-config" );

    FShaderProgramLoader Loader( Config );
    FShaderProgramDesc Desc;
    Desc.Name                          = "Env";
    Desc.Defines["PROGRAM_DEFINE"]     = "from-program";
    Desc.VirtualIncludes["extra.glsl"] = "vec4 ExtraTint() { return vec4( 1.0 ); }\n";

    const FShaderSetResult Loaded = Loader.LoadForwardPassShaderSet( Desc );
    LUMEN_CHECK( Loaded );
    if ( not Loaded ) [[unlikely]]
    {
        return;
    }

    const FString Vertex = VertexText( **Loaded );
    LUMEN_CHECK( Vertex.find( "#define SHARED_DEFINE from-config" ) != FString::npos );
    LUMEN_CHECK( Vertex.find( "#define PROGRAM_DEFINE from-program" ) != FString::npos );
    LUMEN_CHECK( Vertex.find( "#define PROGRAM_DEFINE from-config" ) == FString::npos );
}

LUMEN_TEST( ShaderProgramLoader, VirtualIncludeFromProgramLoads )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    FileSystem->AddFile( "Shaders/Virtual.vert", FString( "#version 460 core\n#include \"virtual.glsl\"\n"
                                                          "layout( location = 0 ) in vec3 InPosition;\n"
                                                          "void main() { gl_Position = VirtualTint(); }\n" ) );
    FileSystem->AddFile( "Shaders/Virtual.frag", FString( "#version 460 core\n#include \"virtual.glsl\"\n"
                                                          "layout( location = 0 ) out vec4 OutColor;\n"
                                                          "void main() { OutColor = VirtualTint(); }\n" ) );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Shaders" } ) );
    FShaderProgramDesc Desc;
    Desc.Name                            = "Virtual";
    Desc.VirtualIncludes["virtual.glsl"] = "vec4 VirtualTint() { return vec4( 1.0 ); }\n";

    const FShaderSetResult Loaded = Loader.LoadShaderSet( Desc );
    LUMEN_CHECK( Loaded );
    if ( not Loaded ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK( VertexText( **Loaded ).find( "VirtualTint()" ) != FString::npos );
}

LUMEN_TEST( ShaderProgramLoader, DuplicateAndEmptyNamesRejected )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddForwardProgramFiles( FileSystem, "Shaders/", "Triangle", 3U );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Shaders" } ) );
    const FShaderSetResult Loaded = Loader.LoadForwardPassShaderSet( "Triangle" );
    LUMEN_CHECK( Loaded );

    const FShaderSetResult Duplicate = Loader.LoadShaderSet( "Triangle" );
    LUMEN_CHECK_FALSE( Duplicate.HasValue() );
    if ( Duplicate ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( std::move( Duplicate ).Error().Code, EShaderIssueCode::InvalidInput );
    LUMEN_CHECK( Loader.FindShaderSet( "Triangle" ).HasValue() );

    const FShaderSetResult Empty = Loader.LoadShaderSet( FShaderProgramDesc{} );
    LUMEN_CHECK_FALSE( Empty.HasValue() );
    if ( Empty ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( std::move( Empty ).Error().Code, EShaderIssueCode::InvalidInput );
}

LUMEN_TEST( ShaderProgramLoader, EmptyEntryPointRejected )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddProgramFiles( FileSystem, "Shaders/", "NoEntry", 3U );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Shaders" } ) );
    FShaderProgramDesc Desc;
    Desc.Name       = "NoEntry";
    Desc.EntryPoint = "";

    const FShaderSetResult Loaded = Loader.LoadShaderSet( Desc );
    LUMEN_CHECK_FALSE( Loaded.HasValue() );
    if ( Loaded ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( std::move( Loaded ).Error().Code, EShaderIssueCode::InvalidInput );
    LUMEN_CHECK_FALSE( Loader.FindShaderSet( "NoEntry" ).HasValue() );
}

LUMEN_TEST( ShaderProgramLoader, MissingFileIsTransactional )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Shaders" } ) );
    const FShaderSetResult Loaded = Loader.LoadShaderSet( "Ghost" );
    LUMEN_CHECK_FALSE( Loaded.HasValue() );
    if ( Loaded ) [[unlikely]]
    {
        return;
    }
    const FShaderCompileError Error = std::move( Loaded ).Error();
    LUMEN_CHECK_EQ( Error.Code, EShaderIssueCode::SourceNotFound );
    LUMEN_CHECK( Error.Message.find( "Ghost.vert" ) != FString::npos );
    LUMEN_CHECK_FALSE( Loader.FindShaderSet( "Ghost" ).HasValue() );
}

LUMEN_TEST( ShaderProgramLoader, GenericAcceptsSmallBlockForwardPassRejects )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddProgramFiles( FileSystem, "Shaders/", "Small", 1U );
    AddProgramFiles( FileSystem, "Shaders/", "SmallForward", 1U );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Shaders" } ) );
    const FShaderSetResult Generic = Loader.LoadShaderSet( "Small" );
    LUMEN_CHECK( Generic );
    if ( not Generic ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( ( *Generic )->InlineConstantBytes, 64U );

    const FShaderSetResult Forward = Loader.LoadForwardPassShaderSet( "SmallForward" );
    LUMEN_CHECK_FALSE( Forward.HasValue() );
    if ( Forward ) [[unlikely]]
    {
        return;
    }
    const FShaderCompileError Error = std::move( Forward ).Error();
    LUMEN_CHECK_EQ( Error.Code, EShaderIssueCode::InvalidInput );
    LUMEN_CHECK( Error.Message.find( "SmallForward" ) != FString::npos );
    LUMEN_CHECK( Error.Message.find( "Frame" ) != FString::npos );
    LUMEN_CHECK_FALSE( Loader.FindShaderSet( "SmallForward" ).HasValue() );
}

LUMEN_TEST( ShaderProgramLoader, NoBlockGenericZeroForwardRejects )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddProgramFiles( FileSystem, "Shaders/", "Blockless", 0U );
    AddProgramFiles( FileSystem, "Shaders/", "BlocklessForward", 0U );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Shaders" } ) );
    const FShaderSetResult Generic = Loader.LoadShaderSet( "Blockless" );
    LUMEN_CHECK( Generic );
    if ( not Generic ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( ( *Generic )->InlineConstantBytes, 0U );

    const FShaderSetResult Forward = Loader.LoadForwardPassShaderSet( "BlocklessForward" );
    LUMEN_CHECK_FALSE( Forward.HasValue() );
    LUMEN_CHECK_FALSE( Loader.FindShaderSet( "BlocklessForward" ).HasValue() );
}

LUMEN_TEST( ShaderProgramLoader, OversizedBlockAcceptedByForwardPass )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddForwardProgramFiles( FileSystem, "Shaders/", "Wide", 4U );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Shaders" } ) );
    const FShaderSetResult Loaded = Loader.LoadForwardPassShaderSet( "Wide" );
    LUMEN_CHECK( Loaded );
    if ( not Loaded ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( ( *Loaded )->InlineConstantBytes, 256U );
}

LUMEN_TEST( ShaderProgramLoader, MismatchedBlocksRejected )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    FileSystem->AddFile( "Shaders/Mismatch.vert", MakeVertexSource( 3U ) );
    FileSystem->AddFile( "Shaders/Mismatch.frag", MakePixelSource( 1U ) );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Shaders" } ) );
    const FShaderSetResult Loaded = Loader.LoadShaderSet( "Mismatch" );
    LUMEN_CHECK_FALSE( Loaded.HasValue() );
    if ( Loaded ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( std::move( Loaded ).Error().Code, EShaderIssueCode::InvalidInput );
    LUMEN_CHECK_FALSE( Loader.FindShaderSet( "Mismatch" ).HasValue() );

    FileSystem->AddFile( "Shaders/MismatchForward.vert", MakeVertexSource( 3U ) );
    FileSystem->AddFile( "Shaders/MismatchForward.frag", MakePixelSource( 1U ) );
    const FShaderSetResult ForwardLoaded = Loader.LoadForwardPassShaderSet( "MismatchForward" );
    LUMEN_CHECK_FALSE( ForwardLoaded.HasValue() );
    if ( ForwardLoaded ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( std::move( ForwardLoaded ).Error().Code, EShaderIssueCode::InvalidInput );
    LUMEN_CHECK_FALSE( Loader.FindShaderSet( "MismatchForward" ).HasValue() );
}

LUMEN_TEST( ShaderProgramLoader, CompileFailureIsTransactional )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    FileSystem->AddFile( "Shaders/Broken.vert", FString( "#version 460 core\n"
                                                         "layout( std140, binding = 0 ) uniform LumenForward\n"
                                                         "{\n"
                                                         "    dvec4 Unsupported;\n"
                                                         "};\n"
                                                         "layout( location = 0 ) in vec3 InPosition;\n"
                                                         "void main() { gl_Position = vec4( InPosition, 1.0 ); }\n" ) );
    FileSystem->AddFile( "Shaders/Broken.frag", MakePixelSource( 3U ) );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Shaders" } ) );
    const FShaderSetResult Loaded = Loader.LoadForwardPassShaderSet( "Broken" );
    LUMEN_CHECK_FALSE( Loaded.HasValue() );
    if ( Loaded ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( std::move( Loaded ).Error().Code, EShaderIssueCode::ReflectionFailed );
    LUMEN_CHECK_FALSE( Loader.FindShaderSet( "Broken" ).HasValue() );
}

LUMEN_TEST( ShaderProgramLoader, CustomEntryPointPropagated )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddProgramFiles( FileSystem, "Shaders/", "Custom", 3U );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Shaders" } ) );
    FShaderProgramDesc Desc;
    Desc.Name       = "Custom";
    Desc.EntryPoint = "CustomMain";

    /**
     * INFO: The forward contract pins the `main` entry point, so propagation of a custom
     *       entry point is exercised on the generic load instead.
     */

    const FShaderSetResult Loaded = Loader.LoadShaderSet( Desc );
    LUMEN_CHECK( Loaded );
    if ( not Loaded ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( ( *Loaded )->VertexEntryPoint, FString( "CustomMain" ) );
    LUMEN_CHECK_EQ( ( *Loaded )->PixelEntryPoint, FString( "CustomMain" ) );
}

LUMEN_TEST( ShaderProgramLoader, CacheSharedAcrossLoads )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddForwardProgramFiles( FileSystem, "Shaders/", "Shared", 3U );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Shaders" } ) );
    const FShaderSetResult First = Loader.LoadForwardPassShaderSet( FShaderProgramDesc{ .Name               = "First",
                                                                                        .VertexSourceFile   = "Shared.vert",
                                                                                        .PixelSourceFile    = "Shared.frag",
                                                                                        .IncludeDirectories = {},
                                                                                        .Defines            = {},
                                                                                        .VirtualIncludes    = {} } );
    LUMEN_CHECK( First );
    if ( not First ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( Loader.GetStats().CacheHits, 0U );

    const FShaderSetResult Second = Loader.LoadForwardPassShaderSet( FShaderProgramDesc{ .Name               = "Second",
                                                                                         .VertexSourceFile   = "Shared.vert",
                                                                                         .PixelSourceFile    = "Shared.frag",
                                                                                         .IncludeDirectories = {},
                                                                                         .Defines            = {},
                                                                                         .VirtualIncludes    = {} } );
    LUMEN_CHECK( Second );
    if ( not Second ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( Loader.GetStats().CacheHits, 2U );
    LUMEN_CHECK_FALSE( *First == *Second );
}

LUMEN_TEST( ShaderProgramLoader, ForwardRejectsMissingColorAttribute )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    FileSystem->AddFile( "Shaders/NoColor.vert",
                         FString( "#version 460 core\n"
                                  "layout( std140, binding = 0 ) uniform LumenForward\n"
                                  "{\n"
                                  "    mat4 View;\n"
                                  "    mat4 Projection;\n"
                                  "    mat4 World;\n"
                                  "} Frame;\n"
                                  "layout( location = 0 ) in vec3 InPosition;\n"
                                  "void main() { gl_Position = Frame.World * vec4( InPosition, 1.0 ); }\n" ) );
    FileSystem->AddFile( "Shaders/NoColor.frag", MakePixelSource( 3U ) );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Shaders" } ) );
    const FShaderSetResult Loaded = Loader.LoadForwardPassShaderSet( "NoColor" );
    LUMEN_CHECK_FALSE( Loaded.HasValue() );
    if ( Loaded ) [[unlikely]]
    {
        return;
    }
    const FShaderCompileError Error = std::move( Loaded ).Error();
    LUMEN_CHECK_EQ( Error.Code, EShaderIssueCode::InvalidInput );
    LUMEN_CHECK( Error.Message.find( "NoColor" ) != FString::npos );
    LUMEN_CHECK( Error.Message.find( "location 0 and location 1" ) != FString::npos );
    LUMEN_CHECK_FALSE( Loader.FindShaderSet( "NoColor" ).HasValue() );
}

namespace
{

    /**
     * INFO: One stage whose InBlockName block holds InMatrices mat4 members instanced as InInstance; an
     *       empty block name omits the block. The vertex stage declares one attribute, the pixel stage one output.
     */

    [[nodiscard]] FString MakeBlockStageSource ( const Bool bInVertex,
                                                 const FStringView InBlockName,
                                                 const FStringView InInstance,
                                                 const UInt32 InMatrices,
                                                 const FStringView InEntry = "main" ) noexcept
    {
        FString Source = "#version 460 core\n";
        if ( not InBlockName.empty() )
        {
            Source += "layout( std140, binding = 0 ) uniform ";
            Source += InBlockName;
            Source += "\n{\n";
            for ( UInt32 Index = 0U; Index < InMatrices; ++Index )
            {
                Source += "    mat4 Mat";
                Source += ToString( static_cast<UInt64>( Index ) );
                Source += ";\n";
            }
            Source += "} ";
            Source += InInstance;
            Source += ";\n";
        }
        Source += bInVertex ? "layout( location = 0 ) in vec3 InPosition;\n" : "layout( location = 0 ) out vec4 OutColor;\n";
        Source += "void ";
        Source += InEntry;
        Source += bInVertex ? " () { gl_Position = vec4( InPosition, 1.0 ); }\n" : " () { OutColor = vec4( 1.0 ); }\n";
        return Source;
    }

    /* */

    /** @brief Adds the two stages of a directory program under names the loader must never depend on. */
    void AddDirectoryProgram ( const TSharedPtr<Filesystem::FMemoryFileSystem> &InFileSystem,
                               const FStringView InDirectory,
                               const FStringView InBlockName,
                               const FStringView InInstance,
                               const UInt32 InMatrices ) noexcept
    {
        FString Directory( InDirectory );
        InFileSystem->AddFile( Directory + "zeta.frag", MakeBlockStageSource( false, InBlockName, InInstance, InMatrices ) );
        InFileSystem->AddFile( Directory + "alpha.vert", MakeBlockStageSource( true, InBlockName, InInstance, InMatrices ) );
        InFileSystem->AddFile( Directory + "notes.txt", "not a shader stage" );
    }

    /* */

    [[nodiscard]] FDirectoryProgramDesc MakeDirectoryDesc ( const FStringView InDirectory ) noexcept
    {
        FDirectoryProgramDesc Desc;
        Desc.Name                = "Surface";
        Desc.ProgramsDirectory   = FString( InDirectory );
        Desc.InlineBlockName     = "LumenTestFrame";
        Desc.InlineBlockInstance = "Frame";
        Desc.InlineBlockSize     = 128ULL;
        return Desc;
    }

    /* */

    /** @brief Loads InDesc and returns its error; fails the calling test when the load unexpectedly succeeds. */
    [[nodiscard]] FShaderCompileError LoadDirectoryExpectingError ( FShaderProgramLoader &InOutLoader,
                                                                    const FDirectoryProgramDesc &InDesc )
    {
        FShaderSetResult Loaded = InOutLoader.LoadDirectoryProgram( InDesc );
        LUMEN_CHECK_FALSE( Loaded.HasValue() );
        if ( Loaded ) [[unlikely]]
        {
            return {};
        }
        LUMEN_CHECK_FALSE( InOutLoader.FindShaderSet( InDesc.Name ).HasValue() );
        return std::move( Loaded ).Error();
    }

} // namespace

LUMEN_TEST( ShaderProgramLoader, DirectoryProgramClassifiesStagesByCompiledStage )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddDirectoryProgram( FileSystem, "Programs/", "LumenTestFrame", "Frame", 2U );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, {} ) );
    const FShaderSetResult Loaded = Loader.LoadDirectoryProgram( MakeDirectoryDesc( "Programs" ) );
    LUMEN_CHECK( Loaded );
    if ( not Loaded ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_EQ( ( *Loaded )->Format, ERenderShaderFormat::Source );
    LUMEN_CHECK_EQ( ( *Loaded )->VertexEntryPoint, FString( "main" ) );
    LUMEN_CHECK_EQ( ( *Loaded )->PixelEntryPoint, FString( "main" ) );
    LUMEN_CHECK_EQ( ( *Loaded )->InlineConstantBytes, 128U );
    LUMEN_CHECK( VertexText( **Loaded ).find( "InPosition" ) != FString::npos );
    LUMEN_CHECK( not( *Loaded )->PixelBytecode.empty() );

    const TOptional<TSharedPtr<const FRenderShaderSet>> Found = Loader.FindShaderSet( "Surface" );
    LUMEN_CHECK( Found.HasValue() );
    if ( Found )
    {
        LUMEN_CHECK( *Found == *Loaded );
    }
    const TOptional<TVector<FString>> Dependencies = Loader.FindDependencies( "Surface" );
    LUMEN_CHECK( Dependencies.HasValue() );
    if ( Dependencies )
    {
        LUMEN_CHECK_EQ( Dependencies->size(), 2ULL );
    }
}

LUMEN_TEST( ShaderProgramLoader, DirectoryProgramResolvesThroughSearchRoots )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddDirectoryProgram( FileSystem, "Shaders/Programs/", "LumenTestFrame", "Frame", 2U );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, { "Missing", "Shaders" } ) );
    LUMEN_CHECK( Loader.LoadDirectoryProgram( MakeDirectoryDesc( "Programs" ) ).HasValue() );
}

LUMEN_TEST( ShaderProgramLoader, DirectoryProgramWithoutBlockContractAcceptsAnyBlock )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddDirectoryProgram( FileSystem, "Programs/", "", "", 0U );

    FDirectoryProgramDesc Desc = MakeDirectoryDesc( "Programs" );
    Desc.InlineBlockName.clear();
    Desc.InlineBlockInstance.clear();
    Desc.InlineBlockSize = 0ULL;

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, {} ) );
    const FShaderSetResult Loaded = Loader.LoadDirectoryProgram( Desc );
    LUMEN_CHECK( Loaded );
    if ( Loaded )
    {
        LUMEN_CHECK_EQ( ( *Loaded )->InlineConstantBytes, 0U );
    }
}

LUMEN_TEST( ShaderProgramLoader, DirectoryProgramRejectsInvalidDescriptions )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddDirectoryProgram( FileSystem, "Programs/", "LumenTestFrame", "Frame", 2U );
    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, {} ) );

    FDirectoryProgramDesc Unnamed = MakeDirectoryDesc( "Programs" );
    Unnamed.Name.clear();
    LUMEN_CHECK_EQ( LoadDirectoryExpectingError( Loader, Unnamed ).Code, EShaderIssueCode::InvalidInput );

    FDirectoryProgramDesc NoEntry = MakeDirectoryDesc( "Programs" );
    NoEntry.EntryPoint.clear();
    LUMEN_CHECK_EQ( LoadDirectoryExpectingError( Loader, NoEntry ).Code, EShaderIssueCode::InvalidInput );

    const FShaderCompileError Missing = LoadDirectoryExpectingError( Loader, MakeDirectoryDesc( "Absent" ) );
    LUMEN_CHECK_EQ( Missing.Code, EShaderIssueCode::SourceNotFound );
    LUMEN_CHECK( Missing.Message.find( "Absent" ) != FString::npos );

    FDirectoryProgramDesc NoDirectory = MakeDirectoryDesc( "" );
    LUMEN_CHECK_EQ( LoadDirectoryExpectingError( Loader, NoDirectory ).Code, EShaderIssueCode::SourceNotFound );
}

LUMEN_TEST( ShaderProgramLoader, DirectoryProgramRejectsDuplicateName )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddDirectoryProgram( FileSystem, "Programs/", "LumenTestFrame", "Frame", 2U );
    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, {} ) );

    LUMEN_CHECK( Loader.LoadDirectoryProgram( MakeDirectoryDesc( "Programs" ) ).HasValue() );
    const FShaderSetResult Second = Loader.LoadDirectoryProgram( MakeDirectoryDesc( "Programs" ) );
    LUMEN_CHECK_FALSE( Second.HasValue() );
    LUMEN_CHECK( Loader.FindShaderSet( "Surface" ).HasValue() );
}

LUMEN_TEST( ShaderProgramLoader, DirectoryProgramRequiresExactlyOneVertexAndOnePixelStage )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    FileSystem->AddFile( "OnlyVertex/a.vert", MakeBlockStageSource( true, "LumenTestFrame", "Frame", 2U ) );
    FileSystem->AddFile( "TwoPixels/a.vert", MakeBlockStageSource( true, "LumenTestFrame", "Frame", 2U ) );
    FileSystem->AddFile( "TwoPixels/b.frag", MakeBlockStageSource( false, "LumenTestFrame", "Frame", 2U ) );
    FileSystem->AddFile( "TwoPixels/c.frag", MakeBlockStageSource( false, "LumenTestFrame", "Frame", 2U ) );
    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, {} ) );

    const FShaderCompileError NoPixel = LoadDirectoryExpectingError( Loader, MakeDirectoryDesc( "OnlyVertex" ) );
    LUMEN_CHECK_EQ( NoPixel.Code, EShaderIssueCode::InvalidInput );
    LUMEN_CHECK( NoPixel.Message.find( "exactly one vertex and one pixel" ) != FString::npos );
    LUMEN_CHECK( NoPixel.Message.find( "found 1 vertex and 0 pixel" ) != FString::npos );

    const FShaderCompileError TwoPixels = LoadDirectoryExpectingError( Loader, MakeDirectoryDesc( "TwoPixels" ) );
    LUMEN_CHECK( TwoPixels.Message.find( "found 1 vertex and 2 pixel" ) != FString::npos );
}

LUMEN_TEST( ShaderProgramLoader, DirectoryProgramEnforcesTheInlineBlockContract )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddDirectoryProgram( FileSystem, "WrongName/", "OtherBlock", "Frame", 2U );
    AddDirectoryProgram( FileSystem, "WrongInstance/", "LumenTestFrame", "Constants", 2U );
    AddDirectoryProgram( FileSystem, "TooSmall/", "LumenTestFrame", "Frame", 1U );
    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, {} ) );

    const FShaderCompileError WrongName = LoadDirectoryExpectingError( Loader, MakeDirectoryDesc( "WrongName" ) );
    LUMEN_CHECK( WrongName.Message.find( "`LumenTestFrame` uniform block" ) != FString::npos );
    LUMEN_CHECK( WrongName.Message.find( "Surface" ) != FString::npos );

    const FShaderCompileError WrongInstance = LoadDirectoryExpectingError( Loader, MakeDirectoryDesc( "WrongInstance" ) );
    LUMEN_CHECK( WrongInstance.Message.find( "instanced as `Frame`" ) != FString::npos );

    const FShaderCompileError TooSmall = LoadDirectoryExpectingError( Loader, MakeDirectoryDesc( "TooSmall" ) );
    LUMEN_CHECK( TooSmall.Message.find( "smaller than the expected 128 bytes" ) != FString::npos );
}

LUMEN_TEST( ShaderProgramLoader, DirectoryProgramRejectsMissingEntryPointAndBlockSizeMismatch )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    FileSystem->AddFile( "NoEntry/a.vert", MakeBlockStageSource( true, "LumenTestFrame", "Frame", 2U ) );
    FileSystem->AddFile( "NoEntry/b.frag", MakeBlockStageSource( false, "LumenTestFrame", "Frame", 2U, "other" ) );
    FileSystem->AddFile( "Mismatch/a.vert", MakeBlockStageSource( true, "LumenTestFrame", "Frame", 2U ) );
    FileSystem->AddFile( "Mismatch/b.frag", MakeBlockStageSource( false, "LumenTestFrame", "Frame", 3U ) );
    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, {} ) );

    const FShaderCompileError NoEntry = LoadDirectoryExpectingError( Loader, MakeDirectoryDesc( "NoEntry" ) );
    LUMEN_CHECK( NoEntry.Message.find( "pixel stage must declare the configured entry point" ) != FString::npos );

    const FShaderCompileError Mismatch = LoadDirectoryExpectingError( Loader, MakeDirectoryDesc( "Mismatch" ) );
    LUMEN_CHECK( Mismatch.Message.find( "differ" ) != FString::npos );
}

namespace
{

    /**
     * INFO: One stage of a path tracing program: the shared frame block, InSceneBuffers storage buffers and one
     *       image on unit InImageUnit. An empty kernel name leaves the role undeclared.
     */

    constexpr UInt32 TestFrameVectors = FRenderPathTracingShaderSet::ExpectedInlineConstantBytes / 16U;

    [[nodiscard]] FString MakeKernelSource ( const FStringView InKernelName,
                                             const UInt32 InSceneBuffers,
                                             const UInt32 InImageUnit    = 0U,
                                             const UInt32 InFrameVectors = TestFrameVectors ) noexcept
    {
        FString Source = "#version 460 core\n";
        if ( not InKernelName.empty() )
        {
            Source += "#pragma lumen_kernel ";
            Source += InKernelName;
            Source += '\n';
        }
        Source += "layout( local_size_x = 8, local_size_y = 8 ) in;\n";
        Source += "layout( std140, binding = 0 ) uniform LumenPathTracingFrame { vec4 Values[";
        Source += ToString( static_cast<UInt64>( InFrameVectors ) );
        Source += "]; } Frame;\n";
        for ( UInt32 Index = 0U; Index < InSceneBuffers; ++Index )
        {
            const FString Slot = ToString( static_cast<UInt64>( Index ) );
            Source +=
                "layout( std430, binding = " + Slot + " ) readonly buffer Scene" + Slot + " { uint Words" + Slot + "[]; };\n";
        }
        Source += "layout( binding = " + ToString( static_cast<UInt64>( InImageUnit ) ) + ", rgba8 ) uniform image2D Target;\n";
        Source += "void main () {}\n";
        return Source;
    }

    /* */

    /** @brief Adds a valid path tracing program under file names that say nothing of the roles. */
    void AddPathTracingProgram ( const TSharedPtr<Filesystem::FMemoryFileSystem> &InFileSystem, const FStringView InDirectory )
    {
        const FString Directory( InDirectory );
        InFileSystem->AddFile( Directory + "m.vert",
                               FString( "#version 460 core\nvoid main () { gl_Position = vec4( 1.0 ); }\n" ) );
        InFileSystem->AddFile(
            Directory + "n.frag",
            FString( "#version 460 core\nlayout( std140, binding = 0 ) uniform LumenPathTracingFrame { vec4 Values[" ) +
                ToString( static_cast<UInt64>( TestFrameVectors ) ) +
                "]; } Frame;\n"
                "layout( binding = 0 ) uniform sampler2D Lighting;\n"
                "layout( location = 0 ) out vec4 OutColor;\n"
                "void main () { OutColor = vec4( 1.0 ); }\n" );
        InFileSystem->AddFile( Directory + "a.comp", MakeKernelSource( "Compose", 6U ) );
        InFileSystem->AddFile( Directory + "b.comp", MakeKernelSource( "Trace", 6U ) );
        InFileSystem->AddFile( Directory + "c.comp", MakeKernelSource( "CloudNoise", 0U ) );
        InFileSystem->AddFile( Directory + "d.comp", MakeKernelSource( "CoarseWavelet", 0U ) );
        InFileSystem->AddFile( Directory + "e.comp", MakeKernelSource( "Reproject", 6U ) );
        InFileSystem->AddFile( Directory + "f.comp", MakeKernelSource( "FineWavelet", 0U ) );
    }

    /* */

    [[nodiscard]] FPathTracingProgramDesc MakePathTracingDesc ( const FStringView InDirectory ) noexcept
    {
        FPathTracingProgramDesc Desc;
        Desc.Name              = "PathTracing";
        Desc.ProgramsDirectory = FString( InDirectory );
        return Desc;
    }

    /* */

    /** @brief Loads the program of InDirectory after replacing one of its files, and returns the error text. */
    [[nodiscard]] FString LoadBrokenPathTracingProgram ( const FStringView InFileName, const FStringView InSource )
    {
        const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
        AddPathTracingProgram( FileSystem, "Programs/" );
        FileSystem->AddFile( FString( "Programs/" ) + FString( InFileName ), FString( InSource ) );

        FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, {} ) );
        FPathTracingShaderSetResult Loaded = Loader.LoadPathTracingShaderSet( MakePathTracingDesc( "Programs" ) );
        LUMEN_CHECK_FALSE( Loaded.HasValue() );
        LUMEN_CHECK_FALSE( Loader.FindPathTracingShaderSet( "PathTracing" ).HasValue() );
        return Loaded ? FString{} : std::move( Loaded ).Error().Message;
    }

} // namespace

LUMEN_TEST( ShaderProgramLoader, PathTracingProgramAssignsKernelsByDeclaredRole )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddPathTracingProgram( FileSystem, "Programs/" );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, {} ) );
    const FPathTracingShaderSetResult Loaded = Loader.LoadPathTracingShaderSet( MakePathTracingDesc( "Programs" ) );
    LUMEN_CHECK( Loaded );
    if ( not Loaded ) [[unlikely]]
    {
        return;
    }

    const FRenderPathTracingShaderSet &Shaders = **Loaded;
    LUMEN_CHECK_TRUE( Shaders.IsComplete() );
    LUMEN_CHECK_EQ( Shaders.InlineConstantBytes, FRenderPathTracingShaderSet::ExpectedInlineConstantBytes );
    LUMEN_CHECK_EQ( Shaders.SceneBufferSlots.size(), 6U );
    const TVector<Byte> &Trace = Shaders.KernelBytecode[static_cast<USize>( EPathTracingKernel::Trace )];
    const FString TraceText( reinterpret_cast<const AnsiChar *>( Trace.data() ), Trace.size() );
    LUMEN_CHECK( TraceText.find( "#pragma lumen_kernel Trace" ) != FString::npos );
    const TOptional<TVector<FString>> Dependencies = Loader.FindDependencies( "PathTracing" );
    LUMEN_CHECK_TRUE( Dependencies.HasValue() );
    LUMEN_CHECK_EQ( Dependencies->size(), 8U );
}

LUMEN_TEST( ShaderProgramLoader, PathTracingProgramRejectsUnknownAndDuplicateKernels )
{
    LUMEN_CHECK( LoadBrokenPathTracingProgram( "b.comp", MakeKernelSource( "Tracer", 6U ) ).find( "no known kernel: Tracer" ) !=
                 FString::npos );
    LUMEN_CHECK( LoadBrokenPathTracingProgram( "b.comp", MakeKernelSource( {}, 6U ) ).find( "no known kernel" ) !=
                 FString::npos );
    LUMEN_CHECK(
        LoadBrokenPathTracingProgram( "b.comp", MakeKernelSource( "Compose", 6U ) ).find( "declare the kernel: Compose" ) !=
        FString::npos );
    LUMEN_CHECK(
        LoadBrokenPathTracingProgram( "z.comp", MakeKernelSource( "Trace", 6U ) ).find( "found 1 vertex, 1 pixel and 7" ) !=
        FString::npos );
}

LUMEN_TEST( ShaderProgramLoader, PathTracingProgramRejectsKernelsOutsideTheContract )
{
    LUMEN_CHECK(
        LoadBrokenPathTracingProgram( "b.comp", MakeKernelSource( "Trace", 5U ) ).find( "'Trace' must declare 6 scene" ) !=
        FString::npos );
    LUMEN_CHECK(
        LoadBrokenPathTracingProgram( "f.comp", MakeKernelSource( "FineWavelet", 1U ) ).find( "'FineWavelet' must declare 0" ) !=
        FString::npos );
    LUMEN_CHECK( LoadBrokenPathTracingProgram( "b.comp", MakeKernelSource( "Trace", 6U, 5U ) ).find( "outside the units" ) !=
                 FString::npos );
    LUMEN_CHECK( LoadBrokenPathTracingProgram( "b.comp", MakeKernelSource( "Trace", 6U, 0U, TestFrameVectors + 1U ) )
                     .find( "differ in size" ) != FString::npos );
}

namespace
{

    /**
     * INFO: One raster stage: its program lines, then a LumenRasterFrame block of InVectors vec4 (none omits it). The
     *       contract of Display is the frame block and two samplers, and no vertex attribute.
     */

    [[nodiscard]] FString MakeRasterSource ( const Bool bInVertex,
                                             const FStringView InPrograms,
                                             const UInt32 InVectors,
                                             const FStringView InExtra = {} ) noexcept
    {
        FString Source = "#version 460 core\n";
        Source += InPrograms;
        if ( InVectors > 0U )
        {
            Source += "layout( std140, binding = 0 ) uniform LumenRasterFrame { vec4 Values[";
            Source += ToString( static_cast<UInt64>( InVectors ) );
            Source += "]; } Frame;\n";
        }
        Source += InExtra;
        Source += bInVertex ? "void main () { gl_Position = vec4( 1.0 ); }\n"
                            : "layout( location = 0 ) out vec4 OutColor;\nvoid main () { OutColor = vec4( 1.0 ); }\n";
        return Source;
    }

    constexpr FStringView DisplayProgramLine{ "#pragma lumen_program Display\n" };
    /** Every program but Display, so that one pixel stage completes the set. */
    constexpr FStringView OtherProgramLines{ "#pragma lumen_program CloudNoise\n#pragma lumen_program SkyIrradiance\n"
                                             "#pragma lumen_program Shadow\n#pragma lumen_program Surface\n"
                                             "#pragma lumen_program Sky\n#pragma lumen_program ResolveSamples\n"
                                             "#pragma lumen_program Taa\n#pragma lumen_program Fxaa\n"
                                             "#pragma lumen_program EmitterLights\n#pragma lumen_program Refraction\n"
                                             "#pragma lumen_program Transmission\n" };
    constexpr UInt32 RasterFrameVectors = FRenderRasterShaderSet::FrameBlockBytes / 16U;

    /* */

    [[nodiscard]] FString MakeRasterVertexSource ( const FStringView InExtra = {} ) noexcept
    {
        FString Programs( DisplayProgramLine );
        Programs += OtherProgramLines;
        return MakeRasterSource( true, Programs, 0U, InExtra );
    }

    /* */

    /** @brief Adds a valid raster set under file names that say nothing of the programs. */
    void AddRasterProgram ( const TSharedPtr<Filesystem::FMemoryFileSystem> &InFileSystem ) noexcept
    {
        InFileSystem->AddFile( "Programs/a.vert", MakeRasterVertexSource() );
        InFileSystem->AddFile( "Programs/b.frag", MakeRasterSource( false, DisplayProgramLine, RasterFrameVectors ) );
        InFileSystem->AddFile( "Programs/o.frag", MakeRasterSource( false, OtherProgramLines, RasterFrameVectors ) );
    }

    /* */

    [[nodiscard]] FRasterProgramDesc MakeRasterDesc () noexcept
    {
        FRasterProgramDesc Desc;
        Desc.Name              = "Raster";
        Desc.ProgramsDirectory = "Programs";
        return Desc;
    }

    /* */

    /** @brief Loads the raster set after replacing or adding one of its files, and returns the error text. */
    [[nodiscard]] FString LoadBrokenRasterProgram ( const FStringView InFileName, const FStringView InSource )
    {
        const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
        AddRasterProgram( FileSystem );
        FileSystem->AddFile( FString( "Programs/" ) + FString( InFileName ), FString( InSource ) );

        FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, {} ) );
        FRasterShaderSetResult Loaded = Loader.LoadRasterShaderSet( MakeRasterDesc() );
        LUMEN_CHECK_FALSE( Loaded.HasValue() );
        LUMEN_CHECK_FALSE( Loader.FindRasterShaderSet( "Raster" ).HasValue() );
        return Loaded ? FString{} : std::move( Loaded ).Error().Message;
    }

} // namespace

LUMEN_TEST( ShaderProgramLoader, RasterSetAssignsStagesByDeclaredProgram )
{
    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    AddRasterProgram( FileSystem );

    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, {} ) );
    const FRasterShaderSetResult Loaded = Loader.LoadRasterShaderSet( MakeRasterDesc() );
    LUMEN_CHECK( Loaded );
    if ( not Loaded ) [[unlikely]]
    {
        return;
    }
    LUMEN_CHECK_TRUE( ( *Loaded )->IsComplete() );
    const FRenderShaderSet &Display = ( *Loaded )->Programs[static_cast<USize>( ERenderRasterProgram::Display )];
    LUMEN_CHECK_EQ( Display.InlineConstantBytes, FRenderRasterShaderSet::FrameBlockBytes );
    LUMEN_CHECK_TRUE( Loader.FindRasterShaderSet( "Raster" ).HasValue() );
    LUMEN_CHECK_EQ( Loader.FindDependencies( "Raster" )->size(), 3ULL );
    LUMEN_CHECK_FALSE( Loader.LoadRasterShaderSet( MakeRasterDesc() ).HasValue() );
}

LUMEN_TEST( ShaderProgramLoader, RasterSetRejectsAbsentDuplicatedAndUnknownPrograms )
{
    LUMEN_CHECK(
        LoadBrokenRasterProgram( "b.frag", MakeRasterSource( false, {}, RasterFrameVectors ) ).find( "declares no program" ) !=
        FString::npos );
    LUMEN_CHECK( LoadBrokenRasterProgram( "c.frag", MakeRasterSource( false, DisplayProgramLine, RasterFrameVectors ) )
                     .find( "Two raster pixel stages declare the program: Display" ) != FString::npos );
    LUMEN_CHECK(
        LoadBrokenRasterProgram( "b.frag", MakeRasterSource( false, "#pragma lumen_program Displai\n", RasterFrameVectors ) )
            .find( "no known program: Displai" ) != FString::npos );
    LUMEN_CHECK(
        LoadBrokenRasterProgram( "b.frag", MakeRasterSource( false, "#pragma lumen_program Count\n", RasterFrameVectors ) )
            .find( "no known program: Count" ) != FString::npos );

    const TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeFileSystem();
    FileSystem->AddFile( "Programs/a.vert", MakeRasterVertexSource() );
    FShaderProgramLoader Loader( MakeLoaderConfig( FileSystem, {} ) );
    FRasterShaderSetResult Loaded = Loader.LoadRasterShaderSet( MakeRasterDesc() );
    LUMEN_CHECK_FALSE( Loaded.HasValue() );
    if ( not Loaded )
    {
        LUMEN_CHECK( std::move( Loaded ).Error().Message.find( "no pixel stage declares this program" ) != FString::npos );
    }
}

LUMEN_TEST( ShaderProgramLoader, RasterSetEnforcesTheProgramContract )
{
    LUMEN_CHECK( LoadBrokenRasterProgram( "b.frag", MakeRasterSource( false, DisplayProgramLine, RasterFrameVectors + 1U ) )
                     .find( "larger than the 512 bytes" ) != FString::npos );
    LUMEN_CHECK( LoadBrokenRasterProgram( "b.frag", MakeRasterSource( false, DisplayProgramLine, 0U ) )
                     .find( "no stage declares the `LumenRasterFrame`" ) != FString::npos );
    LUMEN_CHECK( LoadBrokenRasterProgram( "b.frag", MakeRasterSource( false, DisplayProgramLine, RasterFrameVectors,
                                                                      "layout( binding = 2 ) uniform sampler2D Extra;\n" ) )
                     .find( "outside the units" ) != FString::npos );
    LUMEN_CHECK( LoadBrokenRasterProgram( "a.vert", MakeRasterVertexSource( "layout( location = 0 ) in vec3 InPosition;\n" ) )
                     .find( "vertex attributes" ) != FString::npos );
    LUMEN_CHECK( LoadBrokenRasterProgram( "c.comp", "#version 460 core\nlayout( local_size_x = 8 ) in;\nvoid main () {}\n" )
                     .find( "no compute stage" ) != FString::npos );
}

LUMEN_TEST( ShaderProgramLoader, EngineRasterSetLoadsFromTheRepositoryTree )
{
    /** INFO: The test working directory is the project root. */
    FShaderProgramLoaderConfig Config;
    Config.SearchRoots = { "Source/Shaders/Private", "Source/Shaders/Public" };
    FShaderProgramLoader Loader( std::move( Config ) );
    FRasterProgramDesc Desc;
    Desc.Name                     = "Raster";
    FRasterShaderSetResult Loaded = Loader.LoadRasterShaderSet( Desc );
    LUMEN_CHECK_MSG( Loaded.HasValue(), Loaded.HasValue() ? FString{} : Loaded.Error().Message );
    if ( Loaded )
    {
        LUMEN_CHECK_TRUE( ( *Loaded )->IsComplete() );
    }
}

} // namespace Lumen

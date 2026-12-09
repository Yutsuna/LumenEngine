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

} // namespace Lumen

/**
 * @file ShaderServiceTests.cpp
 * @brief Functional tests for the scoped shader loading service and manifest registry.
 */

#include <Tests/UnitTest.hpp>

#include <Filesystem/MemoryFileSystem.hpp>

#include <Engine/EngineRuntime.hpp>
#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineShaderModule.hpp>

#include <Memory/SharedPtr.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace
{

    /** @brief Minimal engine header text registered as the `Lumen/Forward.glsl` virtual include. */
    [[nodiscard]] FString ForwardHeaderText () noexcept
    {
        return "#ifndef LUMEN_FORWARD_GLSL\n"
               "#define LUMEN_FORWARD_GLSL\n"
               "#define LUMEN_ATTRIB_POSITION 0\n"
               "#define LUMEN_ATTRIB_COLOR 1\n"
               "layout( std140, binding = 0 ) uniform LumenForward\n"
               "{\n"
               "    mat4 View;\n"
               "    mat4 Projection;\n"
               "    mat4 World;\n"
               "} Frame;\n"
               "#endif\n";
    }

    /* */

    [[nodiscard]] FString TriangleVertexText () noexcept
    {
        return "#version 460 core\n"
               "#include <Lumen/Forward.glsl>\n"
               "layout( location = LUMEN_ATTRIB_POSITION ) in vec3 InPosition;\n"
               "layout( location = LUMEN_ATTRIB_COLOR ) in vec3 InColor;\n"
               "layout( location = 0 ) out vec3 Color;\n"
               "void main() { gl_Position = Frame.Projection * Frame.View * Frame.World * vec4( InPosition, 1.0 ); Color = "
               "InColor; }\n";
    }

    /* */

    [[nodiscard]] FString TrianglePixelText () noexcept
    {
        return "#version 460 core\n"
               "layout( location = 0 ) in vec3 Color;\n"
               "layout( location = 0 ) out vec4 OutColor;\n"
               "void main() { OutColor = vec4( Color, 1.0 ); }\n";
    }

    /* */

    /**
     * @brief Caller probe loading programs under one fixed module identity.
     * @details The name is a literal at every call site, matching how generated module
     *          descriptors hand the engine a stable module name.
     */
    class FShaderCallerProbe final : public Runtime::FEngineModule
    {
    public:

        explicit FShaderCallerProbe ( Runtime::FEngineBus &InBus, const AnsiChar *const InName ) noexcept
            : FEngineModule( InBus, InName )
        {
            /* */
        }

        [[nodiscard]] Runtime::TRuntimeResult<TSharedPtr<const FRenderShaderSet>> Load ( const FString &InName ) noexcept
        {
            return CallService( Topics::Shader::Load, InName );
        }

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            return {};
        }
    };

    /* */

    [[nodiscard]] Runtime::FEngineShaderModule::FConfig
    MakeProviderConfig ( const TSharedPtr<Filesystem::FMemoryFileSystem> &InFileSystem ) noexcept
    {
        Runtime::FEngineShaderModule::FConfig Config;
        Config.FileSystem        = StaticCastSharedPtr<Filesystem::IFileSystem>( InFileSystem );
        Config.SearchRoots       = { "Shaders" };
        Config.ForwardHeaderText = ForwardHeaderText();
        return Config;
    }

    /* */

    [[nodiscard]] FShaderManifest MakeTriangleManifest () noexcept
    {
        FShaderManifest Manifest;
        Manifest.OwnerModule = "TriangleGame";
        Manifest.Entries.push_back( FShaderManifestEntry{
            .Name = "Triangle", .VertexFile = "TriangleGame/Triangle.vert", .PixelFile = "TriangleGame/Triangle.frag" } );
        return Manifest;
    }

    /* */

    void AddTriangleFiles ( const TSharedPtr<Filesystem::FMemoryFileSystem> &InFileSystem ) noexcept
    {
        InFileSystem->AddFile( "Shaders/TriangleGame/Triangle.vert", TriangleVertexText() );
        InFileSystem->AddFile( "Shaders/TriangleGame/Triangle.frag", TrianglePixelText() );
    }

} // namespace

LUMEN_TEST( FEngineShaderModule_Load, LoadsProgramInCallerScope )
{
    Runtime::FEngineBus Bus;
    TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    AddTriangleFiles( FileSystem );

    Runtime::FEngineShaderModule Provider( Bus, MakeProviderConfig( FileSystem ) );
    LUMEN_CHECK_HAS_VALUE( Provider.AddManifest( MakeTriangleManifest() ) );
    LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );

    FShaderCallerProbe Probe( Bus, "TriangleGame" );
    const auto Loaded = Probe.Load( "Triangle" );
    LUMEN_CHECK_HAS_VALUE( Loaded );
    if ( Loaded )
    {
        LUMEN_CHECK_EQ( ( *Loaded )->InlineConstantBytes, FRenderShaderSet::ForwardPassInlineConstantBytes );
    }
}

LUMEN_TEST( FEngineShaderModule_Load, QualifiedNameLoadsFromOtherScope )
{
    Runtime::FEngineBus Bus;
    TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    AddTriangleFiles( FileSystem );

    Runtime::FEngineShaderModule Provider( Bus, MakeProviderConfig( FileSystem ) );
    LUMEN_CHECK_HAS_VALUE( Provider.AddManifest( MakeTriangleManifest() ) );
    LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );

    FShaderCallerProbe Probe( Bus, "OtherGame" );
    LUMEN_CHECK_HAS_VALUE( Probe.Load( "TriangleGame/Triangle" ) );
}

LUMEN_TEST( FEngineShaderModule_Load, CallerLessRequestIsRejectedPrecisely )
{
    Runtime::FEngineBus Bus;
    TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    AddTriangleFiles( FileSystem );

    Runtime::FEngineShaderModule Provider( Bus, MakeProviderConfig( FileSystem ) );
    LUMEN_CHECK_HAS_VALUE( Provider.AddManifest( MakeTriangleManifest() ) );
    LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );

    const auto Reply = Bus.Request( Topics::Shader::Load, FString( "Triangle" ) );
    LUMEN_CHECK_HAS_VALUE( Reply );
    if ( Reply )
    {
        LUMEN_CHECK_FALSE( Reply->HasValue() );
        if ( not Reply->HasValue() )
        {
            LUMEN_CHECK_EQ( Reply->Error().Code, EShaderIssueCode::InvalidInput );
            LUMEN_CHECK( Reply->Error().Message.find( "caller context" ) != FString::npos );
        }
    }
}

LUMEN_TEST( FEngineShaderModule_Load, UnknownProgramNamesItsScopedKey )
{
    Runtime::FEngineBus Bus;
    TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    AddTriangleFiles( FileSystem );

    Runtime::FEngineShaderModule Provider( Bus, MakeProviderConfig( FileSystem ) );
    LUMEN_CHECK_HAS_VALUE( Provider.AddManifest( MakeTriangleManifest() ) );
    LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );

    FShaderCallerProbe Probe( Bus, "OtherGame" );
    const auto Loaded = Probe.Load( "Nope" );
    LUMEN_CHECK_HAS_ERROR( Loaded );
    if ( not Loaded )
    {
        LUMEN_CHECK( Loaded.Error().Message.find( "OtherGame/Nope" ) != FString::npos );
    }
}

LUMEN_TEST( FEngineShaderModule_Load, SecondLoadReturnsTheSharedSet )
{
    Runtime::FEngineBus Bus;
    TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    AddTriangleFiles( FileSystem );

    Runtime::FEngineShaderModule Provider( Bus, MakeProviderConfig( FileSystem ) );
    LUMEN_CHECK_HAS_VALUE( Provider.AddManifest( MakeTriangleManifest() ) );
    LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );

    FShaderCallerProbe Probe( Bus, "TriangleGame" );
    const auto First  = Probe.Load( "Triangle" );
    const auto Second = Probe.Load( "Triangle" );
    LUMEN_CHECK_HAS_VALUE( First );
    LUMEN_CHECK_HAS_VALUE( Second );
    if ( First and Second )
    {
        LUMEN_CHECK( *First == *Second );
    }
}

LUMEN_TEST( FEngineShaderModule_Manifest, DuplicateRegistrationIsRejectedWhole )
{
    Runtime::FEngineBus Bus;
    TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    AddTriangleFiles( FileSystem );

    Runtime::FEngineShaderModule Provider( Bus, MakeProviderConfig( FileSystem ) );
    LUMEN_CHECK_HAS_VALUE( Provider.AddManifest( MakeTriangleManifest() ) );
    LUMEN_CHECK_HAS_ERROR( Provider.AddManifest( MakeTriangleManifest() ) );

    FShaderManifest Duplicated;
    Duplicated.OwnerModule = "DupeGame";
    Duplicated.Entries.push_back(
        FShaderManifestEntry{ .Name = "Pair", .VertexFile = "DupeGame/Pair.vert", .PixelFile = "DupeGame/Pair.frag" } );
    Duplicated.Entries.push_back(
        FShaderManifestEntry{ .Name = "Pair", .VertexFile = "DupeGame/Pair.vert", .PixelFile = "DupeGame/Pair.frag" } );
    LUMEN_CHECK_HAS_ERROR( Provider.AddManifest( Duplicated ) );

    /**
     * INFO: The rejected manifest registered nothing: its program stays unknown.
     */

    LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );
    FShaderCallerProbe Probe( Bus, "DupeGame" );
    LUMEN_CHECK_HAS_ERROR( Probe.Load( "Pair" ) );
}

LUMEN_TEST( FEngineShaderModule_Manifest, BatchRegistrationIsAtomic )
{
    Runtime::FEngineBus Bus;
    TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    AddTriangleFiles( FileSystem );

    Runtime::FEngineShaderModule Provider( Bus, MakeProviderConfig( FileSystem ) );
    const TVector<FShaderManifest> Batch{ MakeTriangleManifest(), MakeTriangleManifest() };
    LUMEN_CHECK_HAS_ERROR( Provider.AddManifests( Batch ) );

    /**
     * INFO: A duplicate inside the batch rejects the whole batch: even the first copy
     *       of the duplicated manifest must not be registered.
     */

    LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );
    FShaderCallerProbe Probe( Bus, "TriangleGame" );
    LUMEN_CHECK_HAS_ERROR( Probe.Load( "Triangle" ) );
}

LUMEN_TEST( FEngineShaderModule_Manifest, InvalidNamesAndFilesAreRejected )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineShaderModule Provider( Bus );

    FShaderManifest BadOwner = MakeTriangleManifest();
    BadOwner.OwnerModule     = "Bad-Name";
    LUMEN_CHECK_HAS_ERROR( Provider.AddManifest( BadOwner ) );

    FShaderManifest BadEntry = MakeTriangleManifest();
    BadEntry.Entries[0].Name = "Bad-Name";
    LUMEN_CHECK_HAS_ERROR( Provider.AddManifest( BadEntry ) );

    FShaderManifest AbsoluteFile       = MakeTriangleManifest();
    AbsoluteFile.Entries[0].VertexFile = "/Triangle.vert";
    LUMEN_CHECK_HAS_ERROR( Provider.AddManifest( AbsoluteFile ) );

    FShaderManifest WrongSuffix      = MakeTriangleManifest();
    WrongSuffix.Entries[0].PixelFile = "TriangleGame/Triangle.glsl";
    LUMEN_CHECK_HAS_ERROR( Provider.AddManifest( WrongSuffix ) );
}

LUMEN_TEST( FEngineShaderModule_Start, MissingForwardHeaderFailsStart )
{
    Runtime::FEngineBus Bus;
    TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    Runtime::FEngineShaderModule::FConfig Config;
    Config.FileSystem  = StaticCastSharedPtr<Filesystem::IFileSystem>( FileSystem );
    Config.SearchRoots = { "Shaders" };

    /**
     * INFO: No injected header text: Start falls back to the executable directory copy,
     *       which the empty memory filesystem does not contain.
     */

    Runtime::FEngineShaderModule Provider( Bus, Config );
    const auto Started = Provider.OnStart();
    LUMEN_CHECK_HAS_ERROR( Started );
    if ( not Started )
    {
        LUMEN_CHECK( Started.Error().Message.find( "Forward.glsl" ) != FString::npos );
    }
}

LUMEN_TEST( ShaderManifestRegistry, RegisterClearAndRuntimeForwarding )
{
    /**
     * INFO: The registry is process-wide; measure its size first and clear it at the end
     *       so this test can never leak manifests into another test.
     */

    const USize BeforeCount = GetShaderManifests().size();

    RegisterShaderManifest( MakeTriangleManifest() );
    LUMEN_CHECK_EQ( GetShaderManifests().size(), BeforeCount + 1ULL );

    ClearShaderManifests();
    LUMEN_CHECK_TRUE( GetShaderManifests().empty() );

    Runtime::FEngineConfig Config;
    Config.RuntimeConfig.bHeadless = true;
    Runtime::FEngineRuntime Runtime( Config );
    LUMEN_CHECK_HAS_VALUE( Runtime.RegisterShaderManifest( MakeTriangleManifest() ) );
    LUMEN_CHECK_HAS_ERROR( Runtime.RegisterShaderManifest( MakeTriangleManifest() ) );
}

LUMEN_TEST( FEngineRendererModule_Material, ResolvesShaderInCallerScope )
{
    /**
     * INFO: CreateMaterial resolves the program through Shader.Load with the CALLER's
     *       context (never the renderer's own name), and geometry/material identifiers
     *       come from independent monotonic counters (both first leases carry value 1 in
     *       their own strong type).
     */

    Runtime::FEngineBus Bus;
    TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    AddTriangleFiles( FileSystem );

    Runtime::FEngineShaderModule ShaderProvider( Bus, MakeProviderConfig( FileSystem ) );
    LUMEN_CHECK_HAS_VALUE( ShaderProvider.AddManifest( MakeTriangleManifest() ) );
    LUMEN_CHECK_HAS_VALUE( ShaderProvider.OnStart() );

    Runtime::FEngineConfig Config;
    Runtime::FEngineRendererModule RendererProvider( Bus, Config );
    LUMEN_CHECK_HAS_VALUE( RendererProvider.OnStart() );
    Bus.Advertise( Topics::Frame::PreRender, "Test" );

    const auto Created =
        Bus.Request( Topics::Renderer::CreateMaterial, FMaterialDesc{ .Shader = "Triangle", .Cull = ERenderCullMode::None },
                     Runtime::FBusRequestContext{ .Caller = "TriangleGame" } );
    LUMEN_CHECK_HAS_VALUE( Created );
    LUMEN_CHECK_HAS_VALUE( *Created );
    if ( Created and *Created )
    {
        LUMEN_CHECK_EQ( ( **Created ).GetId(), FRenderMaterialId{ 1ULL } );
    }

    static constexpr Maths::FVec3f Positions[] = {
        Maths::FVec3f( 0.0F, 0.62F, 0.0F ),
        Maths::FVec3f( -0.62F, -0.45F, 0.0F ),
        Maths::FVec3f( 0.62F, -0.45F, 0.0F ),
    };
    static constexpr UInt32 Indices[] = { 0U, 1U, 2U };
    const auto Geometry =
        Bus.Request( Topics::Renderer::CreateGeometry, FGeometryDesc{ .Positions = { Positions }, .Indices = { Indices } } );
    LUMEN_CHECK_HAS_VALUE( Geometry );
    LUMEN_CHECK_HAS_VALUE( *Geometry );
    if ( Geometry and *Geometry )
    {
        LUMEN_CHECK_EQ( ( **Geometry ).GetId(), FRenderGeometryId{ 1ULL } );
    }
}

LUMEN_TEST( FEngineRendererModule_Material, QualifiedNameLoadsWithoutCaller )
{
    Runtime::FEngineBus Bus;
    TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    AddTriangleFiles( FileSystem );

    Runtime::FEngineShaderModule ShaderProvider( Bus, MakeProviderConfig( FileSystem ) );
    LUMEN_CHECK_HAS_VALUE( ShaderProvider.AddManifest( MakeTriangleManifest() ) );
    LUMEN_CHECK_HAS_VALUE( ShaderProvider.OnStart() );

    Runtime::FEngineConfig Config;
    Runtime::FEngineRendererModule RendererProvider( Bus, Config );
    LUMEN_CHECK_HAS_VALUE( RendererProvider.OnStart() );
    Bus.Advertise( Topics::Frame::PreRender, "Test" );

    const auto Created = Bus.Request( Topics::Renderer::CreateMaterial, FMaterialDesc{ .Shader = "TriangleGame/Triangle" } );
    LUMEN_CHECK_HAS_VALUE( Created );
    LUMEN_CHECK_HAS_VALUE( *Created );
}

LUMEN_TEST( FEngineRendererModule_Material, CallerLessUnqualifiedIsRejectedPrecisely )
{
    Runtime::FEngineBus Bus;
    TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    AddTriangleFiles( FileSystem );

    Runtime::FEngineShaderModule ShaderProvider( Bus, MakeProviderConfig( FileSystem ) );
    LUMEN_CHECK_HAS_VALUE( ShaderProvider.AddManifest( MakeTriangleManifest() ) );
    LUMEN_CHECK_HAS_VALUE( ShaderProvider.OnStart() );

    Runtime::FEngineConfig Config;
    Runtime::FEngineRendererModule RendererProvider( Bus, Config );
    LUMEN_CHECK_HAS_VALUE( RendererProvider.OnStart() );
    Bus.Advertise( Topics::Frame::PreRender, "Test" );

    const auto Created = Bus.Request( Topics::Renderer::CreateMaterial, FMaterialDesc{ .Shader = "Triangle" } );
    LUMEN_CHECK_HAS_VALUE( Created );
    LUMEN_CHECK_HAS_ERROR( *Created );
    if ( Created and not *Created )
    {
        LUMEN_CHECK_EQ( ( *Created ).Error().Code, ERendererError::InvalidDesc );
        LUMEN_CHECK_TRUE( ( *Created ).Error().Message.find( "caller scope" ) != FString::npos );
    }
}

LUMEN_TEST( FEngineRendererModule_Material, UnknownProgramNamesScopedKeyAndConsumesNoId )
{
    /**
     * INFO: An unknown program fails eagerly with the scoped key in the diagnostic and
     *       consumes no identifier: the next valid creation still receives identifier 1.
     */

    Runtime::FEngineBus Bus;
    TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    AddTriangleFiles( FileSystem );

    Runtime::FEngineShaderModule ShaderProvider( Bus, MakeProviderConfig( FileSystem ) );
    LUMEN_CHECK_HAS_VALUE( ShaderProvider.AddManifest( MakeTriangleManifest() ) );
    LUMEN_CHECK_HAS_VALUE( ShaderProvider.OnStart() );

    Runtime::FEngineConfig Config;
    Runtime::FEngineRendererModule RendererProvider( Bus, Config );
    LUMEN_CHECK_HAS_VALUE( RendererProvider.OnStart() );
    Bus.Advertise( Topics::Frame::PreRender, "Test" );

    const auto Rejected = Bus.Request( Topics::Renderer::CreateMaterial, FMaterialDesc{ .Shader = "Nope" },
                                       Runtime::FBusRequestContext{ .Caller = "TriangleGame" } );
    LUMEN_CHECK_HAS_VALUE( Rejected );
    LUMEN_CHECK_HAS_ERROR( *Rejected );
    if ( Rejected and not *Rejected )
    {
        LUMEN_CHECK_EQ( ( *Rejected ).Error().Code, ERendererError::ShaderFailed );
        LUMEN_CHECK_TRUE( ( *Rejected ).Error().Message.find( "TriangleGame/Nope" ) != FString::npos );
    }

    const auto Created = Bus.Request( Topics::Renderer::CreateMaterial, FMaterialDesc{ .Shader = "Triangle" },
                                      Runtime::FBusRequestContext{ .Caller = "TriangleGame" } );
    LUMEN_CHECK_HAS_VALUE( Created );
    LUMEN_CHECK_HAS_VALUE( *Created );
    if ( Created and *Created )
    {
        LUMEN_CHECK_EQ( ( **Created ).GetId(), FRenderMaterialId{ 1ULL } );
    }
}

} // namespace Lumen

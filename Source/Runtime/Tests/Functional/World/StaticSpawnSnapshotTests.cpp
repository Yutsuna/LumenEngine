/**
 * @file StaticSpawnSnapshotTests.cpp
 * @brief Critical-path test: a descriptive AStaticActor spawn reaches the published render snapshot.
 */

#include <Tests/UnitTest.hpp>

#include <Filesystem/MemoryFileSystem.hpp>

#include <Actor/StaticActor.hpp>
#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineShaderModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>
#include <Memory/SharedPtr.hpp>
#include <Services/WorldServiceTestAccess.hpp>

#include <utility>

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

    [[nodiscard]] Runtime::FEngineShaderModule::FConfig
    MakeShaderProviderConfig ( const TSharedPtr<Filesystem::FMemoryFileSystem> &InFileSystem ) noexcept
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

    /* */

    [[nodiscard]] FGeometryDesc MakeGeometryDesc () noexcept
    {
        static constexpr Maths::FVec3f Positions[] = {
            Maths::FVec3f( 0.0F, 0.62F, 0.0F ),
            Maths::FVec3f( -0.62F, -0.45F, 0.0F ),
            Maths::FVec3f( 0.62F, -0.45F, 0.0F ),
        };
        static constexpr UInt32 Indices[] = { 0U, 1U, 2U };
        return {
            .Positions = { Positions },
            .Indices   = { Indices },
        };
    }

    /* */

    /** @brief Creates one valid geometry lease through the renderer service. */
    FGeometryHandle CreateGeometry ( Runtime::FEngineBus &InBus )
    {
        auto Created = InBus.Request( Topics::Renderer::CreateGeometry, MakeGeometryDesc() );
        LUMEN_CHECK_HAS_VALUE( Created );
        LUMEN_CHECK_HAS_VALUE( *Created );
        return std::move( **Created );
    }

    /* */

    /** @brief Creates one valid material lease, resolving the qualified Triangle program. */
    FMaterialHandle CreateMaterial ( Runtime::FEngineBus &InBus )
    {
        auto Created = InBus.Request( Topics::Renderer::CreateMaterial, FMaterialDesc{ .Shader = "TriangleGame/Triangle" } );
        LUMEN_CHECK_HAS_VALUE( Created );
        LUMEN_CHECK_HAS_VALUE( *Created );
        return std::move( **Created );
    }

    /* */

    /** @brief Creates a world with render extraction enabled and one authored mesh slot. */
    FWorldOwner CreateRenderWorld ( Runtime::FEngineBus &InBus )
    {
        FWorldDesc Desc;
        Desc.MaxActors = 8ULL;
        Desc.Rendering.Emplace(
            FWorldRenderDesc{ .TransformCapacity = 8ULL, .MeshCapacity = 1ULL, .CameraCapacity = 2ULL, .LightCapacity = 2ULL } );
        auto Created = InBus.Request( Topics::World::Create, Desc );
        LUMEN_CHECK_HAS_VALUE( Created );
        LUMEN_CHECK_HAS_VALUE( *Created );
        return std::move( **Created );
    }

} // namespace

LUMEN_TEST( DescriptiveSpawn, StaticActorReachesSnapshot )
{
    /**
     * INFO: The critical path of the showcase, end to end through the service composition: real geometry and
     *       material leases, a descriptive spawn of AStaticActor carrying both plus its initial transform, one
     *       world tick through the bus, then the published snapshot must carry the mesh record bound to the
     *       actor proxy and the exact spawn matrix. Without this test every prop could silently never appear.
     */
    Runtime::FEngineBus Bus;
    TSharedPtr<Filesystem::FMemoryFileSystem> FileSystem = MakeShared<Filesystem::FMemoryFileSystem>();
    AddTriangleFiles( FileSystem );

    Runtime::FEngineShaderModule ShaderProvider( Bus, MakeShaderProviderConfig( FileSystem ) );
    LUMEN_CHECK_HAS_VALUE( ShaderProvider.AddManifest( MakeTriangleManifest() ) );
    LUMEN_CHECK_HAS_VALUE( ShaderProvider.OnStart() );

    Runtime::FEngineConfig Config;
    Runtime::FEngineRendererModule RendererProvider( Bus, Config );
    LUMEN_CHECK_HAS_VALUE( RendererProvider.OnStart() );

    Runtime::FEngineWorldModule WorldProvider( Bus );
    LUMEN_CHECK_HAS_VALUE( WorldProvider.OnStart() );
    Bus.Advertise( Topics::Frame::Update, "Test" );
    Bus.Advertise( Topics::Frame::PreRender, "Test" );

    const FGeometryHandle Geometry = CreateGeometry( Bus );
    const FMaterialHandle Material = CreateMaterial( Bus );
    FWorldOwner Owner              = CreateRenderWorld( Bus );

    const Maths::FMat4x4f InitialTransform = Maths::FMat4x4f::Translate( Maths::FVec3f{ 3.0F, 0.5F, 0.0F } );
    const FSpawnDesc SpawnDesc{
        .Transform = InitialTransform,
        .Mesh      = TOptional<FMeshAttachment>{ FMeshAttachment{ .Geometry = Geometry, .Material = Material } },
    };
    const auto Spawned = Owner.Spawn<AStaticActor>( SpawnDesc );

    LUMEN_CHECK_HAS_VALUE( Spawned );
    const FActorId ActorId = Spawned->GetId();

    Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );

    FWorld *const WorldPtr = Runtime::Internal::FWorldServiceTestAccess::GetWorld( Owner );
    LUMEN_CHECK_TRUE( WorldPtr->SwapRenderSnapshotReadBuffers() );
    const FRenderSnapshotView View = WorldPtr->GetRenderSnapshot();

    const FRenderMeshRecord *const Found = View.FindMesh( Geometry.GetId() );

    LUMEN_CHECK_TRUE( Found != nullptr );
    LUMEN_CHECK_EQ( View.Meshes.size(), 1ULL );
    LUMEN_CHECK_EQ( Found->MaterialId, Material.GetId() );
    LUMEN_CHECK_EQ( Found->ProxyId.GetValue(), ActorId );

    const TOptional<FRenderTransformRecord> Transform = View.GetTransform( Found->TransformIndex );

    LUMEN_CHECK_HAS_VALUE( Transform );
    LUMEN_CHECK_EQ( Transform->ProxyId.GetValue(), ActorId );
    /* Full-matrix equality: no row/column convention assumption in the test. */
    LUMEN_CHECK_TRUE( Transform->WorldTransform == InitialTransform );
}

} // namespace Lumen

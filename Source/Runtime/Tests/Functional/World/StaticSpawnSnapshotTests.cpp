/**
 * @file StaticSpawnSnapshotTests.cpp
 * @brief Critical-path test: a descriptive AStaticActor spawn reaches the published render snapshot.
 */

#include <Tests/UnitTest.hpp>

#include <Functional/Shader/TriangleProgram.hpp>

#include <Functional/Renderer/RendererServiceProbes.hpp>

#include <Actor/StaticActor.hpp>
#include <Memory/SharedPtr.hpp>
#include <Services/WorldServiceTestAccess.hpp>

#include <utility>

namespace Lumen
{

using namespace Tests;

namespace
{

    /** @brief Creates one valid material lease, resolving the qualified Triangle program. */
    FMaterialHandle CreateMaterial ( Runtime::FEngineBus &InBus )
    {
        auto Created = InBus.Request( Topics::Renderer::CreateMaterial, FMaterialDesc{ .Shader = "TriangleGame/Triangle" } );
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
    FTriangleShaderService Shaders( Bus );

    Runtime::FEngineConfig Config;
    Runtime::FEngineRendererModule RendererProvider( Bus, Config );
    LUMEN_CHECK_HAS_VALUE( RendererProvider.OnStart() );

    Runtime::FEngineWorldModule WorldProvider( Bus );
    LUMEN_CHECK_HAS_VALUE( WorldProvider.OnStart() );
    AdvertiseFrames( Bus );

    const FGeometryHandle Geometry = CreateGeometry( Bus );
    const FMaterialHandle Material = CreateMaterial( Bus );
    FWorldOwner Owner              = CreateRenderWorld( Bus, 1ULL );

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

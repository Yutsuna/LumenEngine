/**
 * @file RenderExtractionBenchmarks.cpp
 * @brief Throughput and copied-byte measurements for World-owned snapshot extraction.
 */

#include <World/World.hpp>

#include <Actor/Actor.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

#include <Benchmarks/Benchmark.hpp>
#include <Benchmarks/BenchmarkOptimizer.hpp>

#include <Rendering/RenderRecords.hpp>
#include <Rendering/RenderSnapshotTypes.hpp>
#include <World/WorldSpatialRegistry.hpp>

namespace
{

/** @brief Fixed capacities; zero-allocation publication is asserted by the WorldRenderExtraction integration tests. */
[[nodiscard]] Lumen::FWorldDesc MakeDesc ( const Lumen::USize InCount ) noexcept
{
    Lumen::FWorldDesc Desc;
    Desc.WorkerCount = 1U;
    Desc.MaxActors   = InCount + 16ULL;
    Desc.WorldId     = 99001ULL;
    Desc.Rendering.Emplace( Lumen::FWorldRenderDesc{
        .TransformCapacity = InCount,
        .MeshCapacity      = InCount,
        .CameraCapacity    = InCount,
        .LightCapacity     = InCount,
    } );
    return Desc;
}

/** @brief Minimal actor spawned per benchmarked entity so authored meshes attach through the real path. */
class FBenchmarkActor final : public Lumen::AActor
{
    LUMEN_ACTOR_BODY ( FBenchmarkActor );

public:

    explicit FBenchmarkActor ( const Lumen::FActorId InId ) noexcept : AActor( InId )
    {
        /* */
    }

    void Receive ( const Lumen::FMessage LUMEN_UNUSED &Message ) noexcept override
    {
        /* */
    }
};

void RegisterRawEntities ( Lumen::FWorld &InWorld, const Lumen::USize InCount ) noexcept
{
    for ( Lumen::USize Index = 0ULL; Index < InCount; ++Index )
    {
        const Lumen::FActorId EntityId = 1ULL + static_cast<Lumen::FActorId>( Index );
        static_cast<void>( InWorld.GetSpatialRegistry().RegisterSpatialEntity( EntityId ) );
    }
}

[[nodiscard]] Lumen::UInt64 CopiedBytes ( const Lumen::USize InCount, const Lumen::Bool bWithMeshes ) noexcept
{
    constexpr Lumen::UInt64 HeaderBytes = sizeof( Lumen::FRenderSnapshotHeader );
    const Lumen::UInt64 RecordBytes =
        sizeof( Lumen::FRenderTransformRecord ) + ( bWithMeshes ? sizeof( Lumen::FRenderMeshRecord ) : 0ULL );
    return HeaderBytes + ( static_cast<Lumen::UInt64>( InCount ) * RecordBytes );
}

} // namespace

/** @brief Baseline: publishing an empty complete snapshot at increasing reserved capacities. */
LUMEN_BENCHMARK_ARGS( FWorldRenderExtraction, Idle, 100, 1000, 10000 )
{
    const Lumen::USize Count = static_cast<Lumen::USize>( State.GetArgument() );
    Lumen::FWorld World( MakeDesc( Count ) );

    State.SetItemsPerIteration( 1ULL );
    State.SetBytesPerIteration( CopiedBytes( 0ULL, false ) );

    for ( auto _ : State )
    {
        const auto Result = World.PublishRenderSnapshot();
        Lumen::Benchmarks::DoNotOptimize( Result );
    }
}

/** @brief Every transform is dirty and every proxy carries a mesh; exercises remapping and canonical sorting. */
LUMEN_BENCHMARK_ARGS( FWorldRenderExtraction, AllDirty, 100, 1000, 10000 )
{
    const Lumen::USize Count = static_cast<Lumen::USize>( State.GetArgument() );
    Lumen::FWorld World( MakeDesc( Count ) );

    Lumen::TVector<Lumen::FActorId> EntityIds;
    EntityIds.reserve( Count );
    for ( Lumen::USize Index = 0ULL; Index < Count; ++Index )
    {
        auto ActorResult = World.SpawnActor<FBenchmarkActor>();
        LUMEN_CHECK_HAS_VALUE( ActorResult );
        const Lumen::TSharedRef<FBenchmarkActor> Actor = *ActorResult;
        const Lumen::FActorId EntityId                 = Actor->GetId();
        static_cast<void>( World.GetSpatialRegistry().RegisterSpatialEntity( EntityId ) );
        static_cast<void>( World.AttachMesh( EntityId, Lumen::FRenderGeometryId{ EntityId + 100000ULL },
                                             Lumen::FRenderMaterialId{ EntityId + 200000ULL } ) );
        EntityIds.push_back( EntityId );
    }

    State.SetItemsPerIteration( Count );
    State.SetBytesPerIteration( CopiedBytes( Count, true ) );
    Lumen::UInt64 Sequence = 0ULL;

    for ( auto _ : State )
    {
        ++Sequence;
        const Lumen::Float32 Offset = static_cast<Lumen::Float32>( Sequence % 64U );
        for ( Lumen::USize Index = 0ULL; Index < Count; ++Index )
        {
            World.GetSpatialRegistry().UpdateTransform(
                EntityIds[Index], Lumen::Maths::FMat4x4f::Translate( Lumen::Maths::FVec3f{ Offset, Offset, Offset } ) );
        }

        const auto Result = World.PublishRenderSnapshot();
        Lumen::Benchmarks::DoNotOptimize( Result );
    }
}

/** @brief One retirement and one registration per publish; the complete snapshot must still reflect the change. */
LUMEN_BENCHMARK_ARGS( FWorldRenderExtraction, StructuralChurn, 100, 1000, 10000 )
{
    const Lumen::USize Count = static_cast<Lumen::USize>( State.GetArgument() );
    Lumen::FWorld World( MakeDesc( Count ) );
    RegisterRawEntities( World, Count );

    Lumen::FActorId RotatingId = 1ULL;
    Lumen::UInt64 NextId       = static_cast<Lumen::UInt64>( Count ) + 1ULL;

    State.SetItemsPerIteration( 1ULL );
    State.SetBytesPerIteration( CopiedBytes( Count, false ) );

    for ( auto _ : State )
    {
        World.GetSpatialRegistry().UnregisterSpatialEntity( RotatingId );
        static_cast<void>( World.GetSpatialRegistry().RegisterSpatialEntity( NextId ) );
        RotatingId = NextId;
        ++NextId;

        const auto Result = World.PublishRenderSnapshot();
        Lumen::Benchmarks::DoNotOptimize( Result );
    }
}

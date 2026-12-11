/**
 * @file PathTracingBvhTests.cpp
 * @brief Device-free coverage of the path tracing scene builder, BVH and ray queries.
 */

#include <Renderer/PathTracing/PathTracingBvh.hpp>

#include <Tests/UnitTest.hpp>

#include <Maths/Scalar.hpp>
#include <Templates/Array.hpp>

#include <limits>

namespace Lumen
{

namespace
{

    using namespace PathTracing;

    /** @brief Deterministic LCG: reproducible rays without an clock or global state. */
    struct FRayRandom final
    {
        UInt64 State = 0x9E3779B97F4A7C15ULL;

        [[nodiscard]] Float32 Next () noexcept
        {
            State               = State * 6364136223846793005ULL + 1442695040888963407ULL;
            const UInt64 Scaled = ( State >> 33ULL ) % 2000ULL;
            return static_cast<Float32>( Scaled ) * 0.001F - 1.0F;
        }
    };

    /* */

    [[nodiscard]] TOptional<Maths::FTriangleHit3f> BruteForce ( TSpan<const FPTPackedTriangle> InTriangles,
                                                                const Maths::FRay3f &InRay,
                                                                const Float32 InMinT,
                                                                const Float32 InMaxT ) noexcept
    {
        TOptional<Maths::FTriangleHit3f> Best;
        Float32 BestT = InMaxT;
        for ( const FPTPackedTriangle &Triangle : InTriangles )
        {
            const TOptional<Maths::FTriangleHit3f> Hit =
                Maths::IntersectRayTriangle( InRay, Triangle.Vertex0, Triangle.Vertex1, Triangle.Vertex2, 1.0e-12F );
            if ( Hit and Hit->T >= InMinT and Hit->T < BestT )
            {
                BestT = Hit->T;
                Best  = Hit;
            }
        }
        return Best;
    }

} // namespace

LUMEN_TEST( FPTSceneBuilder, BuildsEmptySceneWithoutCrashing )
{
    const TExpected<FPTScene, FRendererError> Built = FPTSceneBuilder{}.Build( {}, {} );
    LUMEN_CHECK_HAS_VALUE( Built );
    if ( not Built )
    {
        return;
    }
    LUMEN_CHECK_TRUE( Built->Nodes.empty() );
    LUMEN_CHECK_TRUE( Built->Triangles.empty() );
    LUMEN_CHECK_EQ( Built->Surfaces.size(), 1ULL );
    LUMEN_CHECK_FALSE(
        TraceRay( *Built, Maths::FRay3f{ Maths::FVec3f{ 0.0F }, Maths::FVec3f{ 0.0F, 0.0F, -1.0F } }, 0.0F, 100.0F ).HasValue() );
}

LUMEN_TEST( FPTSceneBuilder, MatchesBruteForceAtFixedSeed )
{
    TArray<Maths::FVec3f, 3U> Positions{ Maths::FVec3f{ -1.0F, -1.0F, 0.0F }, Maths::FVec3f{ 1.0F, -1.0F, 0.0F },
                                         Maths::FVec3f{ 0.0F, 1.0F, 0.0F } };
    TArray<UInt32, 3U> Indices{ 0U, 1U, 2U };
    FPTMeshInstance Mesh{ .GeometryId = FRenderGeometryId{ 1ULL },
                          .Positions  = Positions,
                          .Indices    = Indices,
                          .World      = Maths::FMat4x4f::Translate( Maths::FVec3f{ 0.0F, 0.0F, -2.0F } ) };

    TArray<FPTMeshInstance, 1U> Meshes{ Mesh };
    const TExpected<FPTScene, FRendererError> Built = FPTSceneBuilder{}.Build( Meshes, {} );
    LUMEN_CHECK_HAS_VALUE( Built );
    if ( not Built )
    {
        return;
    }
    LUMEN_CHECK_EQ( Built->Triangles.size(), 1ULL );
    LUMEN_CHECK_EQ( Built->Nodes.size(), 1ULL );
    LUMEN_CHECK_EQ( Built->Nodes[0].TriangleCount, 1U );

    FRayRandom Random;
    USize Compared = 0ULL;
    for ( USize Sample = 0ULL; Sample < 128ULL; ++Sample )
    {
        const Maths::FVec3f Origin{ Random.Next() * 2.0F, Random.Next() * 2.0F, 2.0F };
        Maths::FVec3f Direction{ Random.Next() * 0.3F, Random.Next() * 0.3F, -1.0F };
        Direction = Direction.NormalizeOr( Maths::FVec3f{ 0.0F, 0.0F, -1.0F } );
        const Maths::FRay3f Ray{ Origin, Direction };
        const TOptional<Maths::FTriangleHit3f> Expected = BruteForce( Built->Triangles, Ray, 1.0e-4F, 20.0F );
        const TOptional<FPTRayHit> Hit                  = TraceRay( *Built, Ray, 1.0e-4F, 20.0F );
        LUMEN_CHECK_EQ( Hit.HasValue(), Expected.HasValue() );
        if ( Hit and Expected )
        {
            LUMEN_CHECK( Maths::IsEqual( Hit->T, Expected->T, 1.0e-4F ) );
            LUMEN_CHECK_TRUE( Hit->Normal.IsFinite() );
        }
        if ( Hit and Expected )
        {
            ++Compared;
        }
    }
    LUMEN_CHECK_TRUE( Compared > 0ULL );
}

LUMEN_TEST( FPTSceneBuilder, FiltersDegenerateAndNonFiniteTriangles )
{
    TArray<Maths::FVec3f, 7U> Positions{ Maths::FVec3f{ 0.0F, 0.0F, 0.0F },
                                         Maths::FVec3f{ 1.0F, 0.0F, 0.0F },
                                         Maths::FVec3f{ 0.0F, 1.0F, 0.0F },
                                         Maths::FVec3f{ 2.0F, 0.0F, 0.0F },
                                         Maths::FVec3f{ 3.0F, 0.0F, 0.0F },
                                         Maths::FVec3f{ 4.0F, 0.0F, 0.0F },
                                         Maths::FVec3f{ 0.0F, 0.0F, std::numeric_limits<Float32>::quiet_NaN() } };
    TArray<UInt32, 9U> Indices{ 0U, 1U, 2U, 3U, 4U, 5U, 0U, 1U, 6U };
    FPTMeshInstance Mesh{ .GeometryId = FRenderGeometryId{ 2ULL },
                          .Positions  = Positions,
                          .Indices    = Indices,
                          .World      = Maths::FMat4x4f::Identity() };
    TArray<FPTMeshInstance, 1U> Meshes{ Mesh };

    const TExpected<FPTScene, FRendererError> Built = FPTSceneBuilder{}.Build( Meshes, {} );
    LUMEN_CHECK_HAS_VALUE( Built );
    if ( not Built )
    {
        return;
    }
    LUMEN_CHECK_EQ( Built->FilteredTriangleCount, 2U );
    LUMEN_CHECK_EQ( Built->Triangles.size(), 1ULL );
}

LUMEN_TEST( FPTSceneBuilder, RejectsCapacityAndInvalidOptions )
{
    TArray<Maths::FVec3f, 9U> Positions{};
    TArray<UInt32, 9U> Indices{};
    for ( UInt32 Triangle = 0U; Triangle < 3U; ++Triangle )
    {
        const Float32 Offset          = static_cast<Float32>( Triangle ) * 2.0F;
        Positions[Triangle * 3U]      = Maths::FVec3f{ Offset, 0.0F, 0.0F };
        Positions[Triangle * 3U + 1U] = Maths::FVec3f{ Offset + 1.0F, 0.0F, 0.0F };
        Positions[Triangle * 3U + 2U] = Maths::FVec3f{ Offset, 1.0F, 0.0F };
        Indices[Triangle * 3U]        = Triangle * 3U;
        Indices[Triangle * 3U + 1U]   = Triangle * 3U + 1U;
        Indices[Triangle * 3U + 2U]   = Triangle * 3U + 2U;
    }
    FPTMeshInstance Mesh{ .GeometryId = FRenderGeometryId{ 3ULL },
                          .Positions  = Positions,
                          .Indices    = Indices,
                          .World      = Maths::FMat4x4f::Identity() };
    TArray<FPTMeshInstance, 1U> Meshes{ Mesh };

    const FPTBuildOptions Capacity{ .MaxTriangles = 2U };
    const TExpected<FPTScene, FRendererError> Rejected = FPTSceneBuilder{}.Build( Meshes, {}, Capacity );
    LUMEN_CHECK_HAS_ERROR( Rejected );
    LUMEN_CHECK_EQ( Rejected.Error().Code, ERendererError::CapacityExceeded );
    LUMEN_CHECK( Rejected.Error().Message.find( "capacity" ) != FString::npos );

    const FPTBuildOptions Invalid{ .MaxTriangles = 0U };
    LUMEN_CHECK_HAS_ERROR( FPTSceneBuilder{}.Build( Meshes, {}, Invalid ) );
}

LUMEN_TEST( FPTSceneBuilder, DedupsByPositionAndNormalAndFlipsMirrorWinding )
{
    /** @brief Two triangles share a corner position but not its normal: both entries must survive. */
    TArray<Maths::FVec3f, 4U> Positions{ Maths::FVec3f{ 0.0F, 0.0F, 0.0F }, Maths::FVec3f{ 1.0F, 0.0F, 0.0F },
                                         Maths::FVec3f{ 0.0F, 1.0F, 0.0F }, Maths::FVec3f{ -1.0F, 0.0F, 0.0F } };
    TArray<Maths::FVec3f, 4U> Normals{ Maths::FVec3f{ 0.0F, 0.0F, 1.0F }, Maths::FVec3f{ 0.0F, 0.0F, 1.0F },
                                       Maths::FVec3f{ 0.0F, 0.0F, 1.0F }, Maths::FVec3f{ 0.0F, 0.0F, 1.0F } };
    Normals[0] = Maths::FVec3f{ 0.70710678F, 0.0F, 0.70710678F };
    TArray<UInt32, 6U> Indices{ 0U, 1U, 2U, 0U, 2U, 3U };

    FPTMeshInstance Mesh{ .GeometryId = FRenderGeometryId{ 4ULL },
                          .Positions  = Positions,
                          .Normals    = Normals,
                          .Indices    = Indices,
                          .World      = Maths::FMat4x4f::Scale( Maths::FVec3f{ -1.0F, 1.0F, 1.0F } ) };
    TArray<FPTMeshInstance, 1U> Meshes{ Mesh };

    const TExpected<FPTScene, FRendererError> Built = FPTSceneBuilder{}.Build( Meshes, {} );
    LUMEN_CHECK_HAS_VALUE( Built );
    if ( not Built )
    {
        return;
    }
    LUMEN_CHECK_EQ( Built->Triangles.size(), 2ULL );
    LUMEN_CHECK_EQ( Built->NormalIndices.size(), 6ULL );
    LUMEN_CHECK_EQ( Built->Normals.size(), 4ULL );

    const Maths::FRay3f Ray{ Maths::FVec3f{ 0.25F, 0.25F, 2.0F }, Maths::FVec3f{ 0.0F, 0.0F, -1.0F } };
    const TOptional<FPTRayHit> Hit = TraceRay( *Built, Ray, 1.0e-4F, 20.0F );
    LUMEN_CHECK_HAS_VALUE( Hit );
    if ( Hit )
    {
        LUMEN_CHECK_TRUE( Hit->Normal.Z > 0.0F );
        LUMEN_CHECK_TRUE( Hit->Normal.IsFinite() );
    }
}

LUMEN_TEST( FPTSceneBuilder, PacksSurfacePrecedenceAndListsEmissives )
{
    TArray<Maths::FVec3f, 3U> Positions{ Maths::FVec3f{ 0.0F, 0.0F, 0.0F }, Maths::FVec3f{ 2.0F, 0.0F, 0.0F },
                                         Maths::FVec3f{ 0.0F, 2.0F, 0.0F } };
    TArray<UInt32, 3U> Indices{ 0U, 1U, 2U };
    FPTMeshInstance Mesh{ .GeometryId = FRenderGeometryId{ 5ULL },
                          .Positions  = Positions,
                          .Indices    = Indices,
                          .World      = Maths::FMat4x4f::Identity() };
    TArray<FPTMeshInstance, 1U> Meshes{ Mesh };
    const TArray<FSurfaceDesc, 1U> Surfaces{
        FSurfaceDesc{ .Metallic = 1.0F, .Transmission = 1.0F, .Emission = Maths::FVec3f{ 2.0F }, .EmissionStrength = 3.0F } };

    const TExpected<FPTScene, FRendererError> Built = FPTSceneBuilder{}.Build( Meshes, Surfaces );
    LUMEN_CHECK_HAS_VALUE( Built );
    if ( not Built )
    {
        return;
    }
    LUMEN_CHECK_EQ( Built->Surfaces.size(), 1ULL );
    LUMEN_CHECK_EQ( Built->Surfaces[0].Metallic, 1.0F );
    LUMEN_CHECK_EQ( Built->Surfaces[0].Transmission, 0.0F );
    LUMEN_CHECK_EQ( Built->Emissives.size(), 1ULL );
    LUMEN_CHECK_TRUE( Built->Emissives[0].Area > 0.0F );
    LUMEN_CHECK_EQ( Built->Emissives[0].TriangleIndex, 0U );
}

} // namespace Lumen

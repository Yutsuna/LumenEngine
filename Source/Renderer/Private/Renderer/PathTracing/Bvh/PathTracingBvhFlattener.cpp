/**
 * @file PathTracingBvhFlattener.cpp
 * @brief Implements mesh validation and world-space flattening: transform, mirror flip and filtering.
 */

#include <Renderer/PathTracing/Bvh/PathTracingBvhFlattener.hpp>

#include <String/StringUtils.hpp>
#include <Templates/Array.hpp>

#include <format>

/**
 * Private
 */

namespace
{

inline Lumen::Maths::FTriangle3f TransformTriangle ( const Lumen::PathTracing::FPTMeshInstance &InMesh,
                                                     const Lumen::UInt32 InIndex0,
                                                     const Lumen::UInt32 InIndex1,
                                                     const Lumen::UInt32 InIndex2 ) noexcept
{
    return {
        .Vertices =
            {
                Lumen::Maths::TransformPoint( InMesh.World, InMesh.Positions[InIndex0] ),
                Lumen::Maths::TransformPoint( InMesh.World, InMesh.Positions[InIndex1] ),
                Lumen::Maths::TransformPoint( InMesh.World, InMesh.Positions[InIndex2] ),
            },
    };
}

/* */

Lumen::TArray<Lumen::Maths::FVec3f, 3ULL> GatherSourceNormals ( const Lumen::PathTracing::FPTMeshInstance &InMesh,
                                                                const Lumen::UInt32 InIndex0,
                                                                const Lumen::UInt32 InIndex1,
                                                                const Lumen::UInt32 InIndex2 ) noexcept
{
    Lumen::TArray<Lumen::Maths::FVec3f, 3ULL> Normals{};
    if ( InMesh.Normals.empty() )
    {
        const Lumen::Maths::FTriangle3f Source = {
            .Vertices =
                {
                    InMesh.Positions[InIndex0],
                    InMesh.Positions[InIndex1],
                    InMesh.Positions[InIndex2],
                },
        };
        const Lumen::Maths::FVec3f Face = Source.FaceNormal();
        Normals[0]                      = Face;
        Normals[1]                      = Face;
        Normals[2]                      = Face;
    }
    else
    {
        Normals[0] = InMesh.Normals[InIndex0];
        Normals[1] = InMesh.Normals[InIndex1];
        Normals[2] = InMesh.Normals[InIndex2];
    }
    return Normals;
}

/* */

inline Lumen::Bool IsUsableTriangle ( const Lumen::Maths::FTriangle3f &InGeometry,
                                      const Lumen::TArray<Lumen::Maths::FVec3f, 3ULL> &InNormals ) noexcept
{

    const Lumen::Bool bFiniteTriangle = InGeometry.IsFinite();
    const Lumen::Bool bFiniteVec      = InNormals[0].IsFinite() and InNormals[1].IsFinite() and InNormals[2].IsFinite();

    return bFiniteTriangle and bFiniteVec and not InGeometry.IsDegenerate();
}

/* */

inline void TransformCornerNormals ( const Lumen::Maths::FMat4x4f &InWorld,
                                     const Lumen::TArray<Lumen::Maths::FVec3f, 3ULL> &InNormals,
                                     const Lumen::Maths::FVec3f &InFallback,
                                     Lumen::PathTracing::FPTBvhTriangle &OutTriangle ) noexcept
{
    /**
     * INFO: Guarded per corner: a normal that transforms to a non-finite value (or normalizes to zero)
     *       falls back to the triangle's own face normal instead of poisoning the packed key.
     */

    for ( Lumen::USize Corner = 0ULL; Corner < 3ULL; ++Corner )
    {
        OutTriangle.Normals[Corner] = Lumen::Maths::TransformNormal( InWorld, InNormals[Corner] ).NormalizeOr( InFallback );
        if ( not OutTriangle.Normals[Corner].IsFinite() ) [[unlikely]]
        {
            OutTriangle.Normals[Corner] = InFallback;
        }
    }
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTBvhFlattener::Flatten () noexcept
{
    /**
     * INFO: Validate and count before reserving, so a rejected scene appends nothing at all.
     */

    LUMEN_EXPECT( TotalTriangles, CountAndValidate() );
    Work.reserve( TotalTriangles );

    for ( const FPTMeshInstance &Mesh : Meshes )
    {
        const Float32 Determinant = Maths::Determinant3( Mesh.World );
        const USize VertexCount   = Mesh.Positions.size();

        for ( USize TriangleBegin = 0ULL; TriangleBegin < Mesh.Indices.size(); TriangleBegin += 3ULL )
        {
            const UInt32 Index0 = Mesh.Indices[TriangleBegin];
            const UInt32 Index1 = Mesh.Indices[TriangleBegin + 1ULL];
            const UInt32 Index2 = Mesh.Indices[TriangleBegin + 2ULL];

            if ( static_cast<USize>( Index0 ) >= VertexCount or static_cast<USize>( Index1 ) >= VertexCount or
                 static_cast<USize>( Index2 ) >= VertexCount ) [[unlikely]]
            {
                return RendererFailure( ERendererError::InvalidDesc, "Path tracing mesh has a dangling vertex index." );
            }

            AppendTransformedTriangle( Mesh, Determinant, Index0, Index1, Index2 );
        }
    }

    return {};
}

/**
 * Private
 */

Lumen::TExpected<Lumen::USize, Lumen::FRendererError> Lumen::PathTracing::FPTBvhFlattener::CountAndValidate () const noexcept
{
    USize TotalTriangles = 0ULL;

    for ( const FPTMeshInstance &Mesh : Meshes )
    {
        const Bool bHasGeometry  = Mesh.Positions.size() >= 3ULL and Mesh.Indices.size() >= 3ULL;
        const Bool bTriangular   = ( Mesh.Indices.size() % 3ULL ) == 0ULL;
        const Bool bNormalsMatch = Mesh.Normals.empty() or Mesh.Normals.size() == Mesh.Positions.size();
        const Bool bValidSurface = static_cast<USize>( Mesh.SurfaceIndex ) < SurfaceCount;

        if ( not bHasGeometry or not bTriangular or not bNormalsMatch or not bValidSurface ) [[unlikely]]
        {
            return RendererFailure( ERendererError::InvalidDesc,
                                    "Path tracing mesh needs triangles, matching normals and a known surface index." );
        }

        TotalTriangles += Mesh.Indices.size() / 3ULL;
        if ( TotalTriangles > static_cast<USize>( MaxTriangles ) ) [[unlikely]]
        {
            FString Message = std::format( "Flattened scene exceeds the BVH triangle capacity of {}", MaxTriangles );
            return RendererFailure( ERendererError::CapacityExceeded, std::move( Message ) );
        }
    }

    return TotalTriangles;
}

/* */

void Lumen::PathTracing::FPTBvhFlattener::AppendTransformedTriangle ( const FPTMeshInstance &InMesh,
                                                                      const Lumen::Float32 InDeterminant,
                                                                      const Lumen::UInt32 InIndex0,
                                                                      const Lumen::UInt32 InIndex1,
                                                                      const Lumen::UInt32 InIndex2 ) noexcept
{
    Maths::FTriangle3f Geometry         = TransformTriangle( InMesh, InIndex0, InIndex1, InIndex2 );
    TArray<Maths::FVec3f, 3ULL> Normals = GatherSourceNormals( InMesh, InIndex0, InIndex1, InIndex2 );

    /**
     * INFO: A mirrored world matrix flips the winding; swap back so the emitted facing matches the source.
     */

    if ( InDeterminant < 0.0F )
    {
        std::swap( Geometry.Vertices[1], Geometry.Vertices[2] );
        std::swap( Normals[1], Normals[2] );
    }

    if ( not IsUsableTriangle( Geometry, Normals ) ) [[unlikely]]
    {
        ++FilteredCount;
        return;
    }

    const Maths::FVec3f Fallback = Geometry.FaceNormal().NormalizeOr( Maths::FVec3f{ 0.0F, 1.0F, 0.0F } );
    FPTBvhTriangle Triangle;
    Triangle.Geometry     = Geometry;
    Triangle.SurfaceIndex = InMesh.SurfaceIndex;

    TransformCornerNormals( InMesh.World, Normals, Fallback, Triangle );
    Work.push_back( Triangle );
}

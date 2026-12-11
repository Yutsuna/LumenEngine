/**
 * @file PathTracingBvh.cpp
 * @brief Implements the deterministic scene flattener, median BVH and CPU ray queries.
 */

#include <Renderer/PathTracing/PathTracingBvh.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

#include <Algo/Sort.hpp>

#include <Maths/Scalar.hpp>
#include <String/StringUtils.hpp>
#include <Templates/Array.hpp>

#include <bit>
#include <limits>

namespace
{

/** @brief Canonicalizes signed zero so the two bit encodings of 0 never duplicate a normal slot. */
Lumen::UInt32 NormalFloatBits ( const Lumen::Float32 InValue ) noexcept
{
    return std::bit_cast<Lumen::UInt32>( InValue == 0.0F ? 0.0F : InValue );
}

/* */

/**
 * @struct FNormalKey
 * @brief Exact six-word (position bits, normal bits) dedup key; no hash and no collision possible.
 */
struct FNormalKey final
{
    Lumen::UInt32 Bits[6]{};

    [[nodiscard]] Lumen::Bool operator==( const FNormalKey &InOther ) const noexcept
    {
        for ( Lumen::USize Index = 0ULL; Index < 6ULL; ++Index )
        {
            if ( Bits[Index] != InOther.Bits[Index] )
            {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] Lumen::Bool operator<( const FNormalKey &InOther ) const noexcept
    {
        for ( Lumen::USize Index = 0ULL; Index < 6ULL; ++Index )
        {
            if ( Bits[Index] != InOther.Bits[Index] )
            {
                return Bits[Index] < InOther.Bits[Index];
            }
        }
        return false;
    }
};

/* */

[[nodiscard]] FNormalKey MakeNormalKey ( const Lumen::Maths::FVec3f &InPosition, const Lumen::Maths::FVec3f &InNormal ) noexcept
{
    return FNormalKey{ { NormalFloatBits( InPosition.X ), NormalFloatBits( InPosition.Y ), NormalFloatBits( InPosition.Z ),
                         NormalFloatBits( InNormal.X ), NormalFloatBits( InNormal.Y ), NormalFloatBits( InNormal.Z ) } };
}

/* */

[[nodiscard]] Lumen::Maths::FVec3f NormalFromKey ( const FNormalKey &InKey ) noexcept
{
    return { std::bit_cast<Lumen::Float32>( InKey.Bits[3] ), std::bit_cast<Lumen::Float32>( InKey.Bits[4] ),
             std::bit_cast<Lumen::Float32>( InKey.Bits[5] ) };
}

/* */

[[nodiscard]] Lumen::PathTracing::FPTPackedSurface PackSurface ( const Lumen::FSurfaceDesc &InSurface ) noexcept
{
    return Lumen::PathTracing::FPTPackedSurface{
        .BaseColor        = InSurface.BaseColor,
        .Metallic         = InSurface.Metallic,
        .Emission         = InSurface.Emission,
        .EmissionStrength = InSurface.EmissionStrength,
        .Roughness        = InSurface.Roughness,
        /**
         * INFO: The single C++ statement of the principled precedence; the packed surface carries
         *        the resolved value so the shader never restates this policy.
         */
        .Transmission = InSurface.Metallic > 0.0F ? 0.0F : InSurface.Transmission,
        .Ior          = InSurface.IOR,
        .Clearcoat    = InSurface.Clearcoat,
    };
}

/* */

/**
 * @struct FWorkTriangle
 * @brief World-space triangle kept between flattening and BVH emission.
 */
struct FWorkTriangle final
{
    Lumen::Maths::FVec3f Vertices[3]{};
    Lumen::Maths::FVec3f Normals[3]{};
    Lumen::Maths::FVec3f Centroid{};
    Lumen::UInt32 SurfaceIndex = 0U;
    Lumen::UInt32 NormalKeys[3]{};
};

/* */

[[nodiscard]] Lumen::Float32 CentroidComponent ( const Lumen::Maths::FVec3f &InCentroid, const Lumen::UInt32 InAxis ) noexcept
{
    switch ( InAxis )
    {
    case 0U:
        return InCentroid.X;
    case 1U:
        return InCentroid.Y;
    default:
        return InCentroid.Z;
    }
}

/* */

[[nodiscard]] Lumen::UInt32 LargestExtentAxis ( const Lumen::Maths::FVec3f &InExtent ) noexcept
{
    if ( InExtent.X >= InExtent.Y and InExtent.X >= InExtent.Z )
    {
        return 0U;
    }
    return InExtent.Y >= InExtent.Z ? 1U : 2U;
}

/* */

/**
 * @brief Pads each box face by `max(1e-4, extent * 1e-4)` so flat geometry keeps a traversable slab.
 */
[[nodiscard]] Lumen::PathTracing::FPTBvhNode MakeNodeBounds ( const Lumen::Maths::FAabb3f &InBounds ) noexcept
{
    const Lumen::Maths::FVec3f Extent = InBounds.Extent();
    const Lumen::Maths::FVec3f Pad{ Lumen::Maths::Max( 1.0e-4F, Extent.X * 1.0e-4F ),
                                    Lumen::Maths::Max( 1.0e-4F, Extent.Y * 1.0e-4F ),
                                    Lumen::Maths::Max( 1.0e-4F, Extent.Z * 1.0e-4F ) };
    return Lumen::PathTracing::FPTBvhNode{ .BoundsMin = InBounds.Min - Pad, .BoundsMax = InBounds.Max + Pad };
}

/* */

[[nodiscard]] Lumen::Bool
AllFinite ( const Lumen::Maths::FVec3f &InA, const Lumen::Maths::FVec3f &InB, const Lumen::Maths::FVec3f &InC ) noexcept
{
    return InA.IsFinite() and InB.IsFinite() and InC.IsFinite();
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::PathTracing::FPTScene, Lumen::FRendererError> Lumen::PathTracing::FPTSceneBuilder::Build (
    TSpan<const FPTMeshInstance> InMeshes, TSpan<const FSurfaceDesc> InSurfaces, const FPTBuildOptions &InOptions ) noexcept
{
    if ( InOptions.MaxTriangles == 0U or InOptions.MaxDepth == 0U or InOptions.MaxDepth > MaxBvhDepth or
         InOptions.LeafTriangleCount == 0U ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc,
                                "BVH build options require a non-zero leaf count, a depth in [1, 32] and a capacity." );
    }

    FPTScene Scene;
    if ( InSurfaces.empty() )
    {
        Scene.Surfaces.push_back( PackSurface( FSurfaceDesc{} ) );
    }
    else
    {
        Scene.Surfaces.reserve( InSurfaces.size() );
        for ( const FSurfaceDesc &Surface : InSurfaces )
        {
            Scene.Surfaces.push_back( PackSurface( Surface ) );
        }
    }

    USize TotalTriangles = 0ULL;
    for ( const FPTMeshInstance &Mesh : InMeshes )
    {
        if ( Mesh.Positions.size() < 3ULL or Mesh.Indices.size() < 3ULL or ( Mesh.Indices.size() % 3ULL ) != 0ULL or
             ( not Mesh.Normals.empty() and Mesh.Normals.size() != Mesh.Positions.size() ) or
             Mesh.SurfaceIndex >= Scene.Surfaces.size() ) [[unlikely]]
        {
            return RendererFailure( ERendererError::InvalidDesc,
                                    "Path tracing mesh needs triangles, matching normals and a known surface index." );
        }
        TotalTriangles += Mesh.Indices.size() / 3ULL;
        if ( TotalTriangles > static_cast<USize>( InOptions.MaxTriangles ) ) [[unlikely]]
        {
            FString Message = "Flattened scene exceeds the BVH triangle capacity of ";
            Message += ToString( static_cast<UInt64>( InOptions.MaxTriangles ) );
            Message += ".";
            return RendererFailure( ERendererError::CapacityExceeded, std::move( Message ) );
        }
    }

    TVector<FWorkTriangle> Work;
    Work.reserve( TotalTriangles );
    for ( const FPTMeshInstance &Mesh : InMeshes )
    {
        const Float32 Determinant = Maths::Determinant3( Mesh.World );
        for ( USize TriangleBegin = 0ULL; TriangleBegin < Mesh.Indices.size(); TriangleBegin += 3ULL )
        {
            const UInt32 Index0 = Mesh.Indices[TriangleBegin];
            const UInt32 Index1 = Mesh.Indices[TriangleBegin + 1ULL];
            const UInt32 Index2 = Mesh.Indices[TriangleBegin + 2ULL];
            if ( Index0 >= Mesh.Positions.size() or Index1 >= Mesh.Positions.size() or Index2 >= Mesh.Positions.size() )
                [[unlikely]]
            {
                return RendererFailure( ERendererError::InvalidDesc, "Path tracing mesh has a dangling vertex index." );
            }

            Maths::FVec3f Vertices[3]{ Maths::TransformPoint( Mesh.World, Mesh.Positions[Index0] ),
                                       Maths::TransformPoint( Mesh.World, Mesh.Positions[Index1] ),
                                       Maths::TransformPoint( Mesh.World, Mesh.Positions[Index2] ) };
            Maths::FVec3f Normals[3]{};
            if ( Mesh.Normals.empty() )
            {
                const Maths::FVec3f Face =
                    ( Mesh.Positions[Index1] - Mesh.Positions[Index0] ).Cross( Mesh.Positions[Index2] - Mesh.Positions[Index0] );
                Normals[0] = Face;
                Normals[1] = Face;
                Normals[2] = Face;
            }
            else
            {
                Normals[0] = Mesh.Normals[Index0];
                Normals[1] = Mesh.Normals[Index1];
                Normals[2] = Mesh.Normals[Index2];
            }

            /**
             * INFO: A mirrored instance reverses the winding; swapping the second and third corners
             *       (with their normals) keeps front faces and ray entry/exit consistent.
             */
            if ( Determinant < 0.0F )
            {
                const Maths::FVec3f SwappedVertex = Vertices[1];
                Vertices[1]                       = Vertices[2];
                Vertices[2]                       = SwappedVertex;
                const Maths::FVec3f SwappedNormal = Normals[1];
                Normals[1]                        = Normals[2];
                Normals[2]                        = SwappedNormal;
            }

            if ( not AllFinite( Vertices[0], Vertices[1], Vertices[2] ) or not AllFinite( Normals[0], Normals[1], Normals[2] ) )
                [[unlikely]]
            {
                ++Scene.FilteredTriangleCount;
                continue;
            }

            const Maths::FVec3f WorldFace = ( Vertices[1] - Vertices[0] ).Cross( Vertices[2] - Vertices[0] );
            if ( WorldFace.LengthSquared() == 0.0F ) [[unlikely]]
            {
                ++Scene.FilteredTriangleCount;
                continue;
            }
            const Maths::FVec3f Fallback = WorldFace.NormalizeOr( Maths::FVec3f{ 0.0F, 1.0F, 0.0F } );

            FWorkTriangle Triangle;
            Triangle.Vertices[0]  = Vertices[0];
            Triangle.Vertices[1]  = Vertices[1];
            Triangle.Vertices[2]  = Vertices[2];
            Triangle.Centroid     = ( Vertices[0] + Vertices[1] + Vertices[2] ) * ( 1.0F / 3.0F );
            Triangle.SurfaceIndex = Mesh.SurfaceIndex;
            for ( USize Corner = 0ULL; Corner < 3ULL; ++Corner )
            {
                Triangle.Normals[Corner] = Maths::TransformNormal( Mesh.World, Normals[Corner] ).NormalizeOr( Fallback );
                if ( not Triangle.Normals[Corner].IsFinite() ) [[unlikely]]
                {
                    Triangle.Normals[Corner] = Fallback;
                }
            }
            Work.push_back( Triangle );
        }
    }

    /**
     * INFO: Exact (position, normal) dedup. Box corners share positions but not normals, so a
     *       position-only key would smooth hard edges; a hash would risk silent collisions.
     */
    TVector<FNormalKey> Keys;
    Keys.reserve( Work.size() * 3ULL );
    for ( const FWorkTriangle &Triangle : Work )
    {
        for ( USize Corner = 0ULL; Corner < 3ULL; ++Corner )
        {
            Keys.push_back( MakeNormalKey( Triangle.Vertices[Corner], Triangle.Normals[Corner] ) );
        }
    }
    Algo::Sort( Keys );

    TVector<FNormalKey> UniqueKeys;
    TVector<UInt32> KeyToUnique;
    UniqueKeys.reserve( Keys.size() );
    KeyToUnique.reserve( Keys.size() );
    for ( const FNormalKey &Key : Keys )
    {
        if ( UniqueKeys.empty() or not( Key == UniqueKeys.back() ) )
        {
            UniqueKeys.push_back( Key );
            const FPTPackedNormal Packed{ .Normal = NormalFromKey( Key ), .Padding = 0.0F };
            Scene.Normals.push_back( Packed );
        }
        KeyToUnique.push_back( static_cast<UInt32>( UniqueKeys.size() - 1ULL ) );
    }
    for ( USize Index = 0ULL; Index < Work.size(); ++Index )
    {
        for ( USize Corner = 0ULL; Corner < 3ULL; ++Corner )
        {
            Work[Index].NormalKeys[Corner] = KeyToUnique[Index * 3ULL + Corner];
        }
    }

    TVector<UInt32> Order;
    Order.reserve( Work.size() );
    for ( UInt32 Index = 0U; Index < static_cast<UInt32>( Work.size() ); ++Index )
    {
        Order.push_back( Index );
    }
    TVector<UInt32> SourceToOutput( Work.size(), 0U );

    struct FNodeRange final
    {
        UInt32 Begin;
        UInt32 End;
        UInt32 Depth;
    };
    TVector<FNodeRange> Stack;
    Stack.push_back( FNodeRange{ 0U, static_cast<UInt32>( Order.size() ), 0U } );
    while ( not Stack.empty() )
    {
        const FNodeRange Range = Stack.back();
        Stack.pop_back();
        const UInt32 Count = Range.End - Range.Begin;
        if ( Count == 0U ) [[unlikely]]
        {
            continue;
        }
        if ( Range.Depth > InOptions.MaxDepth ) [[unlikely]]
        {
            FString Message = "BVH depth exceeds the shader traversal bound of ";
            Message += ToString( static_cast<UInt64>( InOptions.MaxDepth ) );
            Message += ".";
            return RendererFailure( ERendererError::CapacityExceeded, std::move( Message ) );
        }

        Maths::FAabb3f Bounds = Maths::FAabb3f::Empty();
        for ( UInt32 Index = Range.Begin; Index < Range.End; ++Index )
        {
            for ( USize Corner = 0ULL; Corner < 3ULL; ++Corner )
            {
                Bounds.Extend( Work[Order[Index]].Vertices[Corner] );
            }
        }
        FPTBvhNode Node        = MakeNodeBounds( Bounds );
        const UInt32 NodeIndex = static_cast<UInt32>( Scene.Nodes.size() );
        Scene.Depth            = Maths::Max( Scene.Depth, Range.Depth + 1U );

        if ( Count <= InOptions.LeafTriangleCount or Range.Depth >= InOptions.MaxDepth )
        {
            Node.FirstChildOrTriangle = static_cast<UInt32>( Scene.Triangles.size() );
            Node.TriangleCount        = Count;
            Scene.Nodes.push_back( Node );
            for ( UInt32 Index = Range.Begin; Index < Range.End; ++Index )
            {
                const FWorkTriangle &Triangle = Work[Order[Index]];
                SourceToOutput[Order[Index]]  = static_cast<UInt32>( Scene.Triangles.size() );
                const FPTPackedTriangle Packed{ .Vertex0        = Triangle.Vertices[0],
                                                .SurfaceIndex   = Triangle.SurfaceIndex,
                                                .Vertex1        = Triangle.Vertices[1],
                                                .PaddingVertex1 = 0.0F,
                                                .Vertex2        = Triangle.Vertices[2],
                                                .PaddingVertex2 = 0.0F };
                Scene.Triangles.push_back( Packed );
                for ( USize Corner = 0ULL; Corner < 3ULL; ++Corner )
                {
                    Scene.NormalIndices.push_back( Triangle.NormalKeys[Corner] );
                }
            }
            continue;
        }

        /**
         * INFO: Right child is the very next emitted node. Pushing right first and left second
         *       makes the LIFO stack visit the entire left subtree before the right one.
         */
        Node.FirstChildOrTriangle = NodeIndex + 1U;
        Node.TriangleCount        = 0U;
        Scene.Nodes.push_back( Node );

        const Maths::FVec3f Extent = Bounds.Extent();
        const UInt32 Axis          = LargestExtentAxis( Extent );
        const USize BeginIndex     = static_cast<USize>( Range.Begin );
        Algo::Sort( TSpan<UInt32>{ Order.data() + BeginIndex, static_cast<USize>( Count ) },
                    [&Work, Axis] ( const UInt32 InLeft, const UInt32 InRight ) noexcept -> Bool
        {
            return CentroidComponent( Work[InLeft].Centroid, Axis ) < CentroidComponent( Work[InRight].Centroid, Axis );
        } );
        const UInt32 Middle = Range.Begin + Count / 2U;
        Stack.push_back( FNodeRange{ Middle, Range.End, Range.Depth + 1U } );
        Stack.push_back( FNodeRange{ Range.Begin, Middle, Range.Depth + 1U } );
    }

    for ( USize Index = 0ULL; Index < Work.size(); ++Index )
    {
        if ( Scene.Surfaces[Work[Index].SurfaceIndex].EmissionStrength > 0.0F )
        {
            const Maths::FVec3f Edge0 = Work[Index].Vertices[1] - Work[Index].Vertices[0];
            const Maths::FVec3f Edge1 = Work[Index].Vertices[2] - Work[Index].Vertices[0];
            const FPTPackedEmissive Emissive{ .TriangleIndex = SourceToOutput[Index],
                                              .Area          = 0.5F * Edge0.Cross( Edge1 ).Length(),
                                              .PaddingA      = 0.0F,
                                              .PaddingB      = 0.0F };
            Scene.Emissives.push_back( Emissive );
        }
    }
    return Scene;
}

/* */

Lumen::TOptional<Lumen::PathTracing::FPTRayHit> Lumen::PathTracing::TraceRay ( const FPTScene &InScene,
                                                                               const Maths::FRay3f &InRay,
                                                                               const Float32 InMinT,
                                                                               const Float32 InMaxT,
                                                                               const Float32 InDeterminantEpsilon ) noexcept
{
    if ( not InRay.Origin.IsFinite() or not InRay.Direction.IsFinite() or not Maths::IsFinite( InMinT ) or
         not Maths::IsFinite( InMaxT ) or InMaxT < InMinT or InScene.Nodes.empty() ) [[unlikely]]
    {
        return {};
    }

    /**
     * INFO: One extra slot absorbs the root's two children at the deepest emitted level; the
     *       builder still bounds the tree depth to MaxBvhDepth as the GLSL traversal requires.
     */
    TArray<UInt32, MaxBvhDepth + 2U> Stack{};
    USize Top    = 0ULL;
    Stack[Top++] = 0U;
    TOptional<FPTRayHit> Best;
    Float32 BestT = InMaxT;

    while ( Top > 0ULL )
    {
        const UInt32 NodeIndex = Stack[--Top];
        const FPTBvhNode &Node = InScene.Nodes[NodeIndex];
        const Maths::FAabb3f Box{ Node.BoundsMin, Node.BoundsMax };
        if ( not Maths::IntersectsRay( Box, InRay, BestT ) )
        {
            continue;
        }
        if ( Node.TriangleCount == 0U )
        {
            if ( Top + 2ULL > Stack.size() ) [[unlikely]]
            {
                break;
            }
            Stack[Top++] = Node.FirstChildOrTriangle;
            Stack[Top++] = NodeIndex + 1U;
            continue;
        }
        for ( UInt32 Offset = 0U; Offset < Node.TriangleCount; ++Offset )
        {
            const UInt32 TriangleIndex        = Node.FirstChildOrTriangle + Offset;
            const FPTPackedTriangle &Triangle = InScene.Triangles[TriangleIndex];
            const TOptional<Maths::FTriangleHit3f> Hit =
                Maths::IntersectRayTriangle( InRay, Triangle.Vertex0, Triangle.Vertex1, Triangle.Vertex2, InDeterminantEpsilon );
            if ( not Hit or Hit->T < InMinT or Hit->T >= BestT ) [[unlikely]]
            {
                continue;
            }
            const FPTPackedNormal &Normal0 = InScene.Normals[InScene.NormalIndices[3ULL * TriangleIndex]];
            const FPTPackedNormal &Normal1 = InScene.Normals[InScene.NormalIndices[3ULL * TriangleIndex + 1ULL]];
            const FPTPackedNormal &Normal2 = InScene.Normals[InScene.NormalIndices[3ULL * TriangleIndex + 2ULL]];
            const Float32 Weight0          = 1.0F - Hit->U - Hit->V;
            Maths::FVec3f Normal           = Normal0.Normal * Weight0 + Normal1.Normal * Hit->U + Normal2.Normal * Hit->V;
            Normal                         = Normal.NormalizeOr( Normal0.Normal );
            if ( not Normal.IsFinite() ) [[unlikely]]
            {
                continue;
            }
            BestT = Hit->T;
            Best.Emplace( FPTRayHit{ .TriangleIndex = TriangleIndex, .T = Hit->T, .U = Hit->U, .V = Hit->V, .Normal = Normal } );
        }
    }
    return Best;
}

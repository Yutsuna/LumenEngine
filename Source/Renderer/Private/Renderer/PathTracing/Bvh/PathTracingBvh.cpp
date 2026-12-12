/**
 * @file PathTracingBvh.cpp
 * @brief Implements the deterministic scene flattener, surface-area-heuristic BVH and CPU ray queries.
 */

#include <Renderer/PathTracing/Bvh/PathTracingBvh.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvhKeys.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvhSah.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvhTriangle.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

#include <Algo/Sort.hpp>

#include <Maths/Scalar.hpp>
#include <Maths/Triangle.hpp>
#include <String/StringUtils.hpp>
#include <Templates/Array.hpp>

/**
 * Private
 */

namespace
{

/**
 * INFO: Minimum node bounds padding, used to avoid degenerate node bounds.
 */
constexpr Lumen::Float32 MinNodeBoundsPadding = 1.0e-4F;

/**
 * INFO: Node bounds padding scale, used to avoid degenerate node bounds.
 */
constexpr Lumen::Float32 NodeBoundsPaddingScale = 1.0e-4F;

/**
 * INFO: Luminance Weights, the ones the shader rank emitted radiance with.
 */
constexpr Lumen::Float32 LuminanceRed   = 0.2126F;
constexpr Lumen::Float32 LuminanceGreen = 0.7152F;
constexpr Lumen::Float32 LuminanceBlue  = 0.0722F;

/* */

Lumen::PathTracing::FPTPackedSurface PackSurface ( const Lumen::FSurfaceDesc &InSurface ) noexcept
{
    return Lumen::PathTracing::FPTPackedSurface{
        .BaseColor        = InSurface.BaseColor,
        .Metallic         = InSurface.Metallic,
        .Emission         = InSurface.Emission,
        .EmissionStrength = InSurface.EmissionStrength,
        .Roughness        = InSurface.Roughness,
        .Transmission     = InSurface.Metallic > 0.0F ? 0.0F : InSurface.Transmission,
        .Ior              = InSurface.IOR,
        .Clearcoat        = InSurface.Clearcoat,
    };
}

/* */

void PackSurfaces ( Lumen::TSpan<const Lumen::FSurfaceDesc> InSurfaces,
                    Lumen::TVector<Lumen::PathTracing::FPTPackedSurface> &OutSurfaces ) noexcept
{
    if ( InSurfaces.empty() )
    {
        OutSurfaces.push_back( PackSurface( Lumen::FSurfaceDesc{} ) );
        return;
    }

    OutSurfaces.reserve( InSurfaces.size() );
    for ( const Lumen::FSurfaceDesc &Surface : InSurfaces )
    {
        OutSurfaces.push_back( PackSurface( Surface ) );
    }
}

/* */

Lumen::TExpected<Lumen::USize, Lumen::FRendererError>
CountAndValidateMeshes ( Lumen::TSpan<const Lumen::PathTracing::FPTMeshInstance> InMeshes,
                         const Lumen::USize InSurfaceCount,
                         const Lumen::UInt32 InMaxTriangles ) noexcept
{
    Lumen::USize TotalTriangles = 0ULL;
    for ( const Lumen::PathTracing::FPTMeshInstance &Mesh : InMeshes )
    {
        const Lumen::Bool bHasGeometry  = Mesh.Positions.size() >= 3ULL and Mesh.Indices.size() >= 3ULL;
        const Lumen::Bool bTriangular   = ( Mesh.Indices.size() % 3ULL ) == 0ULL;
        const Lumen::Bool bNormalsMatch = Mesh.Normals.empty() or Mesh.Normals.size() == Mesh.Positions.size();
        const Lumen::Bool bValidSurface = static_cast<Lumen::USize>( Mesh.SurfaceIndex ) < InSurfaceCount;

        if ( not bHasGeometry or not bTriangular or not bNormalsMatch or not bValidSurface ) [[unlikely]]
        {
            return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                           "Path tracing mesh needs triangles, matching normals and a known surface index." );
        }

        TotalTriangles += Mesh.Indices.size() / 3ULL;
        if ( TotalTriangles > static_cast<Lumen::USize>( InMaxTriangles ) ) [[unlikely]]
        {
            Lumen::FString Message = "Flattened scene exceeds the BVH triangle capacity of ";
            Message += Lumen::ToString( static_cast<Lumen::UInt64>( InMaxTriangles ) );
            Message += '.';
            return Lumen::RendererFailure( Lumen::ERendererError::CapacityExceeded, std::move( Message ) );
        }
    }
    return TotalTriangles;
}

/* */

void AppendTransformedTriangle ( const Lumen::PathTracing::FPTMeshInstance &InMesh,
                                 const Lumen::Float32 InDeterminant,
                                 const Lumen::UInt32 InIndex0,
                                 const Lumen::UInt32 InIndex1,
                                 const Lumen::UInt32 InIndex2,
                                 Lumen::TVector<Lumen::PathTracing::FPTBvhTriangle> &OutWork,
                                 Lumen::UInt32 &OutFilteredCount ) noexcept
{
    Lumen::Maths::FTriangle3f Geometry{
        .Vertices =
            {
                Lumen::Maths::TransformPoint( InMesh.World, InMesh.Positions[InIndex0] ),
                Lumen::Maths::TransformPoint( InMesh.World, InMesh.Positions[InIndex1] ),
                Lumen::Maths::TransformPoint( InMesh.World, InMesh.Positions[InIndex2] ),
            },
    };
    Lumen::Maths::FVec3f Normals[3]{};
    if ( InMesh.Normals.empty() )
    {
        const Lumen::Maths::FTriangle3f Source{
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

    if ( InDeterminant < 0.0F )
    {
        std::swap( Geometry.Vertices[1], Geometry.Vertices[2] );
        std::swap( Normals[1], Normals[2] );
    }

    if ( not Geometry.IsFinite() or not( Normals[0].IsFinite() and Normals[1].IsFinite() and Normals[2].IsFinite() ) )
        [[unlikely]]
    {
        ++OutFilteredCount;
        return;
    }

    if ( Geometry.IsDegenerate() ) [[unlikely]]
    {
        ++OutFilteredCount;
        return;
    }

    const Lumen::Maths::FVec3f Fallback = Geometry.FaceNormal().NormalizeOr( Lumen::Maths::FVec3f{ 0.0F, 1.0F, 0.0F } );
    Lumen::PathTracing::FPTBvhTriangle Triangle;
    Triangle.Geometry     = Geometry;
    Triangle.SurfaceIndex = InMesh.SurfaceIndex;

    for ( Lumen::USize Corner = 0ULL; Corner < 3ULL; ++Corner )
    {
        Triangle.Normals[Corner] = Lumen::Maths::TransformNormal( InMesh.World, Normals[Corner] ).NormalizeOr( Fallback );
        if ( not Triangle.Normals[Corner].IsFinite() ) [[unlikely]]
        {
            Triangle.Normals[Corner] = Fallback;
        }
    }
    OutWork.push_back( Triangle );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
FlattenMeshInstances ( Lumen::TSpan<const Lumen::PathTracing::FPTMeshInstance> InMeshes,
                       const Lumen::USize InReservedTriangles,
                       Lumen::TVector<Lumen::PathTracing::FPTBvhTriangle> &OutWork,
                       Lumen::UInt32 &OutFilteredCount ) noexcept
{
    OutWork.reserve( InReservedTriangles );
    for ( const Lumen::PathTracing::FPTMeshInstance &Mesh : InMeshes )
    {
        const Lumen::Float32 Determinant = Lumen::Maths::Determinant3( Mesh.World );
        const Lumen::USize VertexCount   = Mesh.Positions.size();

        for ( Lumen::USize TriangleBegin = 0ULL; TriangleBegin < Mesh.Indices.size(); TriangleBegin += 3ULL )
        {
            const Lumen::UInt32 Index0 = Mesh.Indices[TriangleBegin];
            const Lumen::UInt32 Index1 = Mesh.Indices[TriangleBegin + 1ULL];
            const Lumen::UInt32 Index2 = Mesh.Indices[TriangleBegin + 2ULL];
            if ( static_cast<Lumen::USize>( Index0 ) >= VertexCount or static_cast<Lumen::USize>( Index1 ) >= VertexCount or
                 static_cast<Lumen::USize>( Index2 ) >= VertexCount ) [[unlikely]]
            {
                return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                               "Path tracing mesh has a dangling vertex index." );
            }

            AppendTransformedTriangle( Mesh, Determinant, Index0, Index1, Index2, OutWork, OutFilteredCount );
        }
    }
    return {};
}

/* */

void DeduplicateNormals ( Lumen::TVector<Lumen::PathTracing::FPTBvhTriangle> &InOutWork,
                          Lumen::TVector<Lumen::PathTracing::FPTPackedNormal> &OutNormals ) noexcept
{
    Lumen::TVector<Lumen::PathTracing::FPTBvhKeyedNormal> Keyed;
    Keyed.reserve( InOutWork.size() * 3ULL );
    for ( Lumen::USize TriangleIndex = 0ULL; TriangleIndex < InOutWork.size(); ++TriangleIndex )
    {
        const Lumen::PathTracing::FPTBvhTriangle &Triangle = InOutWork[TriangleIndex];
        for ( Lumen::USize Corner = 0ULL; Corner < 3ULL; ++Corner )
        {
            Keyed.push_back( Lumen::PathTracing::FPTBvhKeyedNormal{
                .Key = Triangle.NormalKey( Corner ), .FlatIndex = static_cast<Lumen::UInt32>( TriangleIndex * 3ULL + Corner ) } );
        }
    }
    Lumen::Algo::Sort( Keyed );

    Lumen::TVector<Lumen::UInt32> FlatToUnique( Keyed.size() );
    Lumen::TVector<Lumen::PathTracing::FPTBvhNormalKey> UniqueKeys;
    UniqueKeys.reserve( Keyed.size() );

    for ( const Lumen::PathTracing::FPTBvhKeyedNormal &Entry : Keyed )
    {
        if ( UniqueKeys.empty() or not( Entry.Key == UniqueKeys.back() ) )
        {
            UniqueKeys.push_back( Entry.Key );
            OutNormals.push_back( Lumen::PathTracing::FPTPackedNormal{ .Normal = Entry.Key.ToNormal(), .Padding = 0.0F } );
        }
        FlatToUnique[Entry.FlatIndex] = static_cast<Lumen::UInt32>( UniqueKeys.size() - 1ULL );
    }

    for ( Lumen::USize Index = 0ULL; Index < InOutWork.size(); ++Index )
    {
        for ( Lumen::USize Corner = 0ULL; Corner < 3ULL; ++Corner )
        {
            InOutWork[Index].NormalKeys[Corner] = FlatToUnique[Index * 3ULL + Corner];
        }
    }
}

/* */

Lumen::PathTracing::FPTBvhNode MakeNodeBounds ( const Lumen::Maths::FAabb3f &InBounds ) noexcept
{
    const Lumen::Maths::FVec3f Extent = InBounds.Extent();
    const Lumen::Maths::FVec3f Pad{ Lumen::Maths::Max( MinNodeBoundsPadding, Extent.X * NodeBoundsPaddingScale ),
                                    Lumen::Maths::Max( MinNodeBoundsPadding, Extent.Y * NodeBoundsPaddingScale ),
                                    Lumen::Maths::Max( MinNodeBoundsPadding, Extent.Z * NodeBoundsPaddingScale ) };
    return Lumen::PathTracing::FPTBvhNode{ .BoundsMin = InBounds.Min - Pad, .BoundsMax = InBounds.Max + Pad };
}

/* */

Lumen::Maths::FAabb3f ComputeRangeBounds ( const Lumen::TVector<Lumen::PathTracing::FPTBvhTriangle> &InWork,
                                           const Lumen::TVector<Lumen::UInt32> &InOrder,
                                           const Lumen::UInt32 InBegin,
                                           const Lumen::UInt32 InEnd ) noexcept
{
    Lumen::Maths::FAabb3f Bounds = Lumen::Maths::FAabb3f::Empty();
    for ( Lumen::UInt32 Index = InBegin; Index < InEnd; ++Index )
    {
        const Lumen::PathTracing::FPTBvhTriangle &Triangle = InWork[InOrder[Index]];
        Triangle.ExtendBounds( Bounds );
    }
    return Bounds;
}

/* */

void EmitLeafNode ( const Lumen::UInt32 InNodeIndex,
                    const Lumen::UInt32 InBegin,
                    const Lumen::UInt32 InEnd,
                    const Lumen::TVector<Lumen::PathTracing::FPTBvhTriangle> &InWork,
                    const Lumen::TVector<Lumen::UInt32> &InOrder,
                    Lumen::PathTracing::FPTBvhNode &InOutNode,
                    Lumen::PathTracing::FPTScene &InOutScene,
                    Lumen::TVector<Lumen::UInt32> &OutSourceToOutput ) noexcept
{
    InOutNode.FirstChildOrTriangle = static_cast<Lumen::UInt32>( InOutScene.Triangles.size() );
    InOutNode.TriangleCount        = InEnd - InBegin;
    InOutScene.Nodes[InNodeIndex]  = InOutNode;

    for ( Lumen::UInt32 Index = InBegin; Index < InEnd; ++Index )
    {
        const Lumen::UInt32 SourceIndex                    = InOrder[Index];
        const Lumen::PathTracing::FPTBvhTriangle &Triangle = InWork[SourceIndex];
        OutSourceToOutput[SourceIndex]                     = static_cast<Lumen::UInt32>( InOutScene.Triangles.size() );

        InOutScene.Triangles.push_back( Triangle.Pack() );
        for ( Lumen::USize Corner = 0ULL; Corner < 3ULL; ++Corner )
        {
            InOutScene.NormalIndices.push_back( Triangle.NormalKeys[Corner] );
        }
    }
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> BuildBvh ( const Lumen::TVector<Lumen::PathTracing::FPTBvhTriangle> &InWork,
                                                         const Lumen::PathTracing::FPTBuildOptions &InOptions,
                                                         Lumen::PathTracing::FPTScene &InOutScene,
                                                         Lumen::TVector<Lumen::UInt32> &OutSourceToOutput ) noexcept
{
    Lumen::TVector<Lumen::UInt32> Order;
    Order.reserve( InWork.size() );
    for ( Lumen::UInt32 Index = 0U; Index < static_cast<Lumen::UInt32>( InWork.size() ); ++Index )
    {
        Order.push_back( Index );
    }
    OutSourceToOutput.assign( InWork.size(), 0U );

    struct FNodeRange final
    {
        Lumen::UInt32 NodeIndex;
        Lumen::UInt32 Begin;
        Lumen::UInt32 End;
        Lumen::UInt32 Depth;
    };

    InOutScene.Nodes.push_back( Lumen::PathTracing::FPTBvhNode{} );
    Lumen::TVector<FNodeRange> Stack;
    Stack.push_back( FNodeRange{ 0U, 0U, static_cast<Lumen::UInt32>( Order.size() ), 0U } );

    while ( not Stack.empty() )
    {
        const FNodeRange Range = Stack.back();
        Stack.pop_back();

        const Lumen::UInt32 Count = Range.End - Range.Begin;
        LUMEN_ASSERT( Count > 0U );
        if ( Range.Depth > InOptions.MaxDepth ) [[unlikely]]
        {
            Lumen::FString Message = "BVH depth exceeds the shader traversal bound of ";
            Message += Lumen::ToString( static_cast<Lumen::UInt64>( InOptions.MaxDepth ) );
            Message += '.';
            return Lumen::RendererFailure( Lumen::ERendererError::CapacityExceeded, std::move( Message ) );
        }

        const Lumen::Maths::FAabb3f Bounds  = ComputeRangeBounds( InWork, Order, Range.Begin, Range.End );
        Lumen::PathTracing::FPTBvhNode Node = MakeNodeBounds( Bounds );
        InOutScene.Depth                    = Lumen::Maths::Max( InOutScene.Depth, Range.Depth + 1U );

        if ( Count <= InOptions.LeafTriangleCount or Range.Depth >= InOptions.MaxDepth )
        {
            EmitLeafNode( Range.NodeIndex, Range.Begin, Range.End, InWork, Order, Node, InOutScene, OutSourceToOutput );
            continue;
        }

        Lumen::PathTracing::FPTBvhSahSplitter Splitter{
            Lumen::TSpan<const Lumen::PathTracing::FPTBvhTriangle>{ InWork.data(), InWork.size() },
            Lumen::TSpan<Lumen::UInt32>{ Order.data(), Order.size() }, Range.Begin, Range.End };
        const Lumen::UInt32 Middle          = Splitter.SplitMiddle();
        const Lumen::UInt32 LeftChildIndex  = static_cast<Lumen::UInt32>( InOutScene.Nodes.size() );
        const Lumen::UInt32 RightChildIndex = LeftChildIndex + 1U;
        LUMEN_ASSERT( RightChildIndex == LeftChildIndex + 1U );

        Node.FirstChildOrTriangle         = LeftChildIndex;
        Node.TriangleCount                = 0U;
        InOutScene.Nodes[Range.NodeIndex] = Node;
        InOutScene.Nodes.push_back( Lumen::PathTracing::FPTBvhNode{} );
        InOutScene.Nodes.push_back( Lumen::PathTracing::FPTBvhNode{} );

        Stack.push_back( FNodeRange{ RightChildIndex, Middle, Range.End, Range.Depth + 1U } );
        Stack.push_back( FNodeRange{ LeftChildIndex, Range.Begin, Middle, Range.Depth + 1U } );
    }
    return {};
}

/* */

/** @brief Luminance of the radiance a packed surface emits. */
inline Lumen::Float32 EmittedLuminance ( const Lumen::PathTracing::FPTPackedSurface &InSurface ) noexcept
{
    const Lumen::Maths::FVec3f &Emission = InSurface.Emission;
    return InSurface.EmissionStrength * ( LuminanceRed * Emission.X + LuminanceGreen * Emission.Y + LuminanceBlue * Emission.Z );
}

/* */

/**
 * @brief Lists the emissive triangles with the probability of sampling each, proportional to its emitted power
 *        (area times emitted luminance), and their running sum. Triangles that emit nothing are left out.
 * @return The total emitted power, the normalisation the shaders use to evaluate the sampling density.
 */
Lumen::Float32 ExtractEmissives ( const Lumen::TVector<Lumen::PathTracing::FPTBvhTriangle> &InWork,
                                  const Lumen::TVector<Lumen::UInt32> &InSourceToOutput,
                                  const Lumen::TVector<Lumen::PathTracing::FPTPackedSurface> &InSurfaces,
                                  Lumen::TVector<Lumen::PathTracing::FPTPackedEmissive> &OutEmissives ) noexcept
{
    Lumen::Float64 TotalPower = 0.0;
    for ( Lumen::USize Index = 0ULL; Index < InWork.size(); ++Index )
    {
        const Lumen::Float32 Luminance = EmittedLuminance( InSurfaces[InWork[Index].SurfaceIndex] );
        if ( not( Luminance > 0.0F ) )
        {
            continue;
        }

        const Lumen::Float32 Area  = InWork[Index].Geometry.Area();
        const Lumen::Float32 Power = Area * Luminance;
        if ( not( Power > 0.0F ) or not Lumen::Maths::IsFinite( Power ) )
        {
            continue;
        }

        TotalPower += static_cast<Lumen::Float64>( Power );
        OutEmissives.push_back( Lumen::PathTracing::FPTPackedEmissive{
            .TriangleIndex = InSourceToOutput[Index],
            .Area          = Area,
            .Cdf           = 0.0F,
            .Probability   = Power,
        } );
    }

    if ( OutEmissives.empty() )
    {
        return 0.0F;
    }

    Lumen::Float64 Running = 0.0;
    for ( Lumen::PathTracing::FPTPackedEmissive &Emissive : OutEmissives )
    {
        const Lumen::Float64 Probability = static_cast<Lumen::Float64>( Emissive.Probability ) / TotalPower;
        Running += Probability;
        Emissive.Probability = static_cast<Lumen::Float32>( Probability );
        Emissive.Cdf         = static_cast<Lumen::Float32>( Running );
    }
    OutEmissives.back().Cdf = 1.0F;
    return static_cast<Lumen::Float32>( TotalPower );
}

/* */

Lumen::Maths::FVec3f InterpolateHitNormal ( const Lumen::PathTracing::FPTScene &InScene,
                                            const Lumen::UInt32 InTriangleIndex,
                                            const Lumen::Maths::FTriangleHit3f &InHit ) noexcept
{
    const Lumen::USize NormalBase       = 3ULL * static_cast<Lumen::USize>( InTriangleIndex );
    const Lumen::Maths::FVec3f &Normal0 = InScene.Normals[InScene.NormalIndices[NormalBase]].Normal;
    const Lumen::Maths::FVec3f &Normal1 = InScene.Normals[InScene.NormalIndices[NormalBase + 1ULL]].Normal;
    const Lumen::Maths::FVec3f &Normal2 = InScene.Normals[InScene.NormalIndices[NormalBase + 2ULL]].Normal;
    const Lumen::Float32 Weight0        = 1.0F - InHit.U - InHit.V;
    const Lumen::Maths::FVec3f Normal   = Normal0 * Weight0 + Normal1 * InHit.U + Normal2 * InHit.V;
    return Normal.NormalizeOr( Normal0 );
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTBuildOptions::Validate () const noexcept
{
    if ( MaxTriangles == 0U or MaxDepth == 0U or MaxDepth > MaxBvhDepth or LeafTriangleCount == 0U ) [[unlikely]]
    {
        FString Message = "BVH build options require non-zero capacity and leaf count, and depth in [1, ";
        Message += ToString( static_cast<UInt64>( MaxBvhDepth ) );
        Message += "].";
        return RendererFailure( ERendererError::InvalidDesc, std::move( Message ) );
    }
    return {};
}

/* */

Lumen::TExpected<Lumen::PathTracing::FPTScene, Lumen::FRendererError> Lumen::PathTracing::FPTSceneBuilder::Build (
    TSpan<const FPTMeshInstance> InMeshes, TSpan<const FSurfaceDesc> InSurfaces, const FPTBuildOptions &InOptions ) noexcept
{
    LUMEN_TRY( InOptions.Validate() );

    FPTScene Scene;
    PackSurfaces( InSurfaces, Scene.Surfaces );
    LUMEN_EXPECT( TotalTriangles, CountAndValidateMeshes( InMeshes, Scene.Surfaces.size(), InOptions.MaxTriangles ) );

    TVector<Lumen::PathTracing::FPTBvhTriangle> Work;
    LUMEN_TRY( FlattenMeshInstances( InMeshes, TotalTriangles, Work, Scene.FilteredTriangleCount ) );
    DeduplicateNormals( Work, Scene.Normals );

    if ( Work.empty() )
    {
        return Scene;
    }

    TVector<UInt32> SourceToOutput;
    LUMEN_TRY( BuildBvh( Work, InOptions, Scene, SourceToOutput ) );
    Scene.EmissivePower = ExtractEmissives( Work, SourceToOutput, Scene.Surfaces, Scene.Emissives );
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
            LUMEN_ASSERT( Top + 2ULL <= Stack.size() );
            if ( Top + 2ULL > Stack.size() ) [[unlikely]]
            {
                break;
            }
            Stack[Top++] = Node.FirstChildOrTriangle + 1U;
            Stack[Top++] = Node.FirstChildOrTriangle;
            continue;
        }
        for ( UInt32 Offset = 0U; Offset < Node.TriangleCount; ++Offset )
        {
            const UInt32 TriangleIndex                 = Node.FirstChildOrTriangle + Offset;
            const FPTPackedTriangle &Triangle          = InScene.Triangles[TriangleIndex];
            const TOptional<Maths::FTriangleHit3f> Hit = Maths::IntersectRayTriangle(
                InRay, Maths::FTriangle3f{ .Vertices = { Triangle.Vertex0, Triangle.Vertex1, Triangle.Vertex2 } },
                InDeterminantEpsilon );
            if ( not Hit or Hit->T < InMinT or Hit->T >= BestT ) [[unlikely]]
            {
                continue;
            }
            const Maths::FVec3f Normal = InterpolateHitNormal( InScene, TriangleIndex, *Hit );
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

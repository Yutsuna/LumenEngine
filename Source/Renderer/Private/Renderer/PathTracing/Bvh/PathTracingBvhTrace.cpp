/**
 * @file PathTracingBvhTrace.cpp
 * @brief Implements the CPU ray query over the packed scene, mirroring the shader traversal contract.
 */

#include <Renderer/PathTracing/Bvh/PathTracingBvh.hpp>

#include <Templates/Array.hpp>

/**
 * Public
 */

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
        const Maths::FAabb3f Box{ .Min = Node.BoundsMin, .Max = Node.BoundsMax };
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
            const Maths::FVec3f Normal = InScene.InterpolateNormal( TriangleIndex, *Hit );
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

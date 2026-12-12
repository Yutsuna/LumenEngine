/**
 * @file Bvh.glsl
 * @brief Bounding volume hierarchy traversal: closest hit and any hit share one implementation.
 */

#ifndef LUMEN_PT_SCENE_BVH_GLSL
#define LUMEN_PT_SCENE_BVH_GLSL

#include <Lumen/Core/Math.glsl>
#include <Lumen/Geometry/Aabb.glsl>
#include <Lumen/Geometry/Ray.glsl>
#include <Lumen/Geometry/Triangle.glsl>

#include <Lumen/PathTracing/Scene/Hit.glsl>

/**
 * @brief Walks the hierarchy once. With InAnyHit the walk stops at the first intersection (shadow rays),
 *        otherwise it keeps shrinking the interval until the closest one is found.
 * @details InAnyHit is a constant at every call site, so the compiler folds the branch away: there is a
 *          single traversal loop to read and to fix, not one per query kind.
 *          A subtree that would overflow the stack is skipped instead of written out of bounds.
 */
bool BvhTraverse ( const FRay InRay, const bool InAnyHit, out FHit OutHit )
{
    OutHit = MakeNoHit( InRay.TMax );
    if ( Frame.Scene.NodeCount == 0u )
    {
        return false;
    }

    const vec3 InverseDirection = SafeInverse( InRay.Direction );

    uint Stack[LUMEN_PT_BVH_STACK_SIZE];
    uint StackSize   = 0u;
    Stack[StackSize] = 0u;
    StackSize += 1u;

    while ( StackSize > 0u )
    {
        StackSize -= 1u;
        const FBvhNode Node = LoadBvhNode( Stack[StackSize] );
        float NodeEntry;
        if ( !RayAabbIntersectsEntry( InRay.Origin, InverseDirection, InRay.TMin, OutHit.Distance, Node.BoundsMin, Node.BoundsMax,
                                      NodeEntry ) )
        {
            continue;
        }

        if ( Node.TriangleCount == 0u )
        {
            if ( StackSize + 2u > uint( LUMEN_PT_BVH_STACK_SIZE ) )
            {
                continue;
            }

            /**
             * INFO: Visit the nearer child first (stack pops the last pushed): finding a close hit
             *       early shrinks OutHit.Distance and prunes the far subtree on its own entry test.
             *       Children the ray misses entirely are not pushed at all.
             */
            const uint LeftChild     = Node.FirstChildOrTriangle;
            const uint RightChild    = LeftChild + 1u;
            const FBvhNode LeftNode  = LoadBvhNode( LeftChild );
            const FBvhNode RightNode = LoadBvhNode( RightChild );
            float LeftEntry;
            float RightEntry;
            const bool bLeftHit  = RayAabbIntersectsEntry( InRay.Origin, InverseDirection, InRay.TMin, OutHit.Distance,
                                                           LeftNode.BoundsMin, LeftNode.BoundsMax, LeftEntry );
            const bool bRightHit = RayAabbIntersectsEntry( InRay.Origin, InverseDirection, InRay.TMin, OutHit.Distance,
                                                           RightNode.BoundsMin, RightNode.BoundsMax, RightEntry );
            uint PushCount       = 0u;
            if ( bLeftHit && bRightHit )
            {
                if ( LeftEntry <= RightEntry )
                {
                    Stack[StackSize]      = RightChild;
                    Stack[StackSize + 1u] = LeftChild;
                }
                else
                {
                    Stack[StackSize]      = LeftChild;
                    Stack[StackSize + 1u] = RightChild;
                }
                PushCount = 2u;
            }
            else if ( bLeftHit )
            {
                Stack[StackSize] = LeftChild;
                PushCount        = 1u;
            }
            else if ( bRightHit )
            {
                Stack[StackSize] = RightChild;
                PushCount        = 1u;
            }
            StackSize += PushCount;
            continue;
        }

        for ( uint Offset = 0u; Offset < Node.TriangleCount; Offset++ )
        {
            const uint TriangleIndex       = Node.FirstChildOrTriangle + Offset;
            const FPackedTriangle Triangle = LoadTriangle( TriangleIndex );

            FRay Candidate = InRay;
            Candidate.TMax = OutHit.Distance;

            float Distance;
            vec2 Barycentric;
            if ( !RayIntersectsTriangle( Candidate, Triangle.Vertex0, Triangle.Vertex1, Triangle.Vertex2, Distance,
                                         Barycentric ) )
            {
                continue;
            }

            OutHit.Distance      = Distance;
            OutHit.TriangleIndex = TriangleIndex;
            OutHit.Barycentric   = Barycentric;
            OutHit.bFound        = true;
            if ( InAnyHit )
            {
                return true;
            }
        }
    }

    return OutHit.bFound;
}

/* */

/**
 * @brief Traces the closest intersection of a ray with the BVH.
 */
bool BvhTraceClosest ( const FRay InRay, out FHit OutHit )
{
    return BvhTraverse( InRay, false, OutHit );
}

/* */

/**
 * @brief Traces the closest intersection of a ray with the BVH.
 */
bool BvhIsOccluded ( const FRay InRay )
{
    FHit Unused;
    return BvhTraverse( InRay, true, Unused );
}

#endif // LUMEN_PT_SCENE_BVH_GLSL

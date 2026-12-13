/**
 * @file Bvh.glsl
 * @brief Bounding volume hierarchy traversal: closest hit, any hit and transmittance share one implementation.
 */

#ifndef LUMEN_PT_SCENE_BVH_GLSL
#define LUMEN_PT_SCENE_BVH_GLSL

#include <Lumen/Core/Math.glsl>
#include <Lumen/Geometry/Aabb.glsl>
#include <Lumen/Geometry/Ray.glsl>
#include <Lumen/Geometry/Triangle.glsl>

#include <Lumen/PathTracing/Scene/Hit.glsl>
#include <Lumen/PathTracing/Scene/Surface.glsl>

/** Closest hit: the interval shrinks to each intersection found. */
const uint BvhQueryClosest = 0u;
/** Any hit: the walk stops at the first intersection. */
const uint BvhQueryAny = 1u;
/** Transmittance: transmissive surfaces attenuate the ray, the first opaque one stops it. */
const uint BvhQueryTransmittance = 2u;

/**
 * @brief Fraction of the light a transmissive surface lets through one of its interfaces, without the
 *        refraction itself: its tint, less the reflection at normal incidence.
 * @details Shadow rays stay straight, so light focused by glass (caustics) is not reproduced; glass casts
 *          a tinted, lighter shadow instead of a black one. The integrator does not count light reached
 *          through glass after a diffuse bounce for the same reason, so nothing is counted twice.
 */
vec3 BvhInterfaceTransmittance ( const FSurface InSurface )
{
    const float NormalReflectance = Square( ( InSurface.Ior - 1.0 ) / ( InSurface.Ior + 1.0 ) );
    return InSurface.BaseColor * ( InSurface.Transmission * ( 1.0 - NormalReflectance ) );
}

/* */

/**
 * @brief Walks the hierarchy once for one of the BvhQuery* kinds.
 * @details InQuery is a constant at every call site, so the compiler folds the branches away: there is a
 *          single traversal loop to read and to fix, not one per query kind. A transmittance query never
 *          shrinks the interval, which visits every triangle along the segment exactly once.
 *          A subtree that would overflow the stack is skipped instead of written out of bounds.
 * @param InOutTransmittance Multiplied by each transmissive interface crossed (transmittance query only).
 * @return Whether an intersection was found; for a transmittance query, whether an opaque one blocks the ray.
 */
bool BvhTraverse ( const FRay InRay, const uint InQuery, out FHit OutHit, inout vec3 InOutTransmittance )
{
    OutHit = MakeNoHit( InRay.TMax );
    if ( Frame.Integrator.NodeCount == 0u )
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

            if ( InQuery == BvhQueryTransmittance )
            {
                const FSurface Surface = LoadSurface( Triangle.SurfaceIndex );
                if ( Surface.Transmission <= 0.0 )
                {
                    return true;
                }
                InOutTransmittance *= BvhInterfaceTransmittance( Surface );
                continue;
            }

            OutHit.Distance      = Distance;
            OutHit.TriangleIndex = TriangleIndex;
            OutHit.Barycentric   = Barycentric;
            OutHit.bFound        = true;
            if ( InQuery == BvhQueryAny )
            {
                return true;
            }
        }
    }

    return OutHit.bFound;
}

/* */

/**
 * @brief Closest intersection of a ray with the BVH.
 */
bool BvhTraceClosest ( const FRay InRay, out FHit OutHit )
{
    vec3 Unused = vec3( 1.0 );
    return BvhTraverse( InRay, BvhQueryClosest, OutHit, Unused );
}

/* */

/**
 * @brief Whether anything intersects the ray.
 */
bool BvhIsOccluded ( const FRay InRay )
{
    FHit Unused;
    vec3 UnusedTransmittance = vec3( 1.0 );
    return BvhTraverse( InRay, BvhQueryAny, Unused, UnusedTransmittance );
}

/* */

/**
 * @brief Fraction of the light that travels along the ray: zero behind an opaque surface, the product of
 *        the interface transmittances of the transmissive surfaces crossed otherwise.
 */
vec3 BvhTransmittance ( const FRay InRay )
{
    FHit Unused;
    vec3 Transmittance = vec3( 1.0 );
    if ( BvhTraverse( InRay, BvhQueryTransmittance, Unused, Transmittance ) )
    {
        return vec3( 0.0 );
    }
    return Transmittance;
}

#endif // LUMEN_PT_SCENE_BVH_GLSL

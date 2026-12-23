/**
 * @file Bvh.glsl
 * @brief Bounding volume hierarchy traversal, one node at a time: closest hits and transmittance share it.
 * @details The walk is a state the caller advances instead of a function that returns once the ray is done. The
 *          invocations of a group run in step: a path that finished its ray can then start the next one while its
 *          neighbours are still walking, where a function would make it wait for the longest ray of the group.
 */

#ifndef LUMEN_PT_SCENE_BVH_GLSL
#define LUMEN_PT_SCENE_BVH_GLSL

#include <Lumen/Core/Math.glsl>
#include <Lumen/Geometry/Aabb.glsl>
#include <Lumen/Geometry/Ray.glsl>
#include <Lumen/Geometry/Triangle.glsl>

#include <Lumen/PathTracing/Scene/Hit.glsl>
#include <Lumen/PathTracing/Scene/Surface.glsl>

/**
 * INFO: The stacks live in memory shared by the group: indexing an array private to an invocation with a value known
 *       only at run time sends it to scratch memory, which is several times slower.
 */
shared uint BvhStacks[LUMEN_PT_TRACE_GROUP_SIZE * LUMEN_PT_BVH_STACK_SIZE];

/**
 * @struct FBvhWalk
 * @brief State of one ray walking the hierarchy.
 */
struct FBvhWalk
{
    FRay Ray;
    vec3 InverseDirection;
    FHit Hit;           /**< Closest intersection so far (closest-hit query only). */
    vec3 Transmittance; /**< Fraction of the light the surfaces crossed let through (transmittance query only). */
    uint Reference;     /**< Child to visit next: an inner node or a leaf. */
    uint StackSize;
    bool bTransmittance; /**< Transmissive surfaces attenuate the ray and the first opaque one stops it. */
    bool bDone;
};

/* */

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
 * @brief Starts walking the hierarchy along a ray.
 * @param InbTransmittance Whether to measure the light that travels along the ray instead of the closest hit.
 */
FBvhWalk BvhBeginWalk ( const FRay InRay, const bool InbTransmittance )
{
    FBvhWalk Walk;
    Walk.Ray              = InRay;
    Walk.InverseDirection = SafeInverse( InRay.Direction );
    Walk.Hit              = MakeNoHit( InRay.TMax );
    Walk.Transmittance    = vec3( 1.0 );
    Walk.Reference        = 0u;
    Walk.StackSize        = 0u;
    Walk.bTransmittance   = InbTransmittance;
    Walk.bDone            = Frame.Integrator.NodeCount == 0u;
    return Walk;
}

/* */

/**
 * @brief Whether the ray crosses a child's bounds before the closest intersection found so far.
 */
bool BvhEntersBounds ( const FBvhWalk InWalk, const vec3 InBoundsMin, const vec3 InBoundsMax, out float OutEntry )
{
    return RayAabbIntersectsEntry( InWalk.Ray.Origin, InWalk.InverseDirection, InWalk.Ray.TMin, InWalk.Hit.Distance, InBoundsMin,
                                   InBoundsMax, OutEntry );
}

/* */

/**
 * @brief Keeps the closest intersection with the triangles of a leaf.
 * @details The two queries do not share this loop: with the kind of query tested inside it, the AMD OpenGL compiler
 *          loses the distance of the hit wherever that kind is a constant.
 */
void BvhVisitLeafForHit ( inout FBvhWalk InOutWalk )
{
    const uint FirstTriangle = InOutWalk.Reference & LUMEN_PT_BVH_LEAF_FIRST_MASK;
    const uint TriangleCount = ( InOutWalk.Reference >> LUMEN_PT_BVH_LEAF_COUNT_SHIFT ) & LUMEN_PT_BVH_LEAF_COUNT_MASK;
    for ( uint Offset = 0u; Offset < TriangleCount; Offset++ )
    {
        const uint TriangleIndex       = FirstTriangle + Offset;
        const FPackedTriangle Triangle = LoadTriangle( TriangleIndex );

        FRay Candidate = InOutWalk.Ray;
        Candidate.TMax = InOutWalk.Hit.Distance;

        float Distance;
        vec2 Barycentric;
        if ( RayIntersectsTriangle( Candidate, Triangle.Vertex0, Triangle.Vertex1, Triangle.Vertex2, Distance, Barycentric ) )
        {
            InOutWalk.Hit.Distance      = Distance;
            InOutWalk.Hit.TriangleIndex = TriangleIndex;
            InOutWalk.Hit.Barycentric   = Barycentric;
            InOutWalk.Hit.bFound        = true;
        }
    }
}

/* */

/**
 * @brief Attenuates the light by the triangles of a leaf the ray crosses; an opaque one stops the walk.
 * @details The interval never shrinks, so every triangle along the segment is visited exactly once.
 */
void BvhVisitLeafForTransmittance ( inout FBvhWalk InOutWalk )
{
    const uint FirstTriangle = InOutWalk.Reference & LUMEN_PT_BVH_LEAF_FIRST_MASK;
    const uint TriangleCount = ( InOutWalk.Reference >> LUMEN_PT_BVH_LEAF_COUNT_SHIFT ) & LUMEN_PT_BVH_LEAF_COUNT_MASK;
    for ( uint Offset = 0u; Offset < TriangleCount; Offset++ )
    {
        const FPackedTriangle Triangle = LoadTriangle( FirstTriangle + Offset );

        float UnusedDistance;
        vec2 UnusedBarycentric;
        if ( !RayIntersectsTriangle( InOutWalk.Ray, Triangle.Vertex0, Triangle.Vertex1, Triangle.Vertex2, UnusedDistance,
                                     UnusedBarycentric ) )
        {
            continue;
        }

        const FSurface Surface = LoadSurface( Triangle.SurfaceIndex );
        if ( Surface.Transmission <= 0.0 )
        {
            InOutWalk.Transmittance = vec3( 0.0 );
            InOutWalk.bDone         = true;
            return;
        }
        InOutWalk.Transmittance *= BvhInterfaceTransmittance( Surface );
    }
}

/* */

/**
 * @brief Visits one node or leaf and moves on to the next; the walk is done when nothing is left to visit.
 */
void BvhAdvanceWalk ( inout FBvhWalk InOutWalk )
{
    if ( ( InOutWalk.Reference & LUMEN_PT_BVH_LEAF_BIT ) == 0u )
    {
        const FBvhNode Node = LoadBvhNode( InOutWalk.Reference );
        float LeftEntry;
        float RightEntry;
        const bool bLeft  = BvhEntersBounds( InOutWalk, Node.LeftMin, Node.LeftMax, LeftEntry );
        const bool bRight = BvhEntersBounds( InOutWalk, Node.RightMin, Node.RightMax, RightEntry );
        if ( bLeft || bRight )
        {
            /**
             * INFO: Visit the nearer child first: finding a close hit early shrinks the interval and prunes the far
             *       subtree on its own entry test. A child the ray misses is not visited at all. The builder bounds the
             *       depth of the tree, so the stack cannot overflow; a deeper tree would lose a subtree, not write
             *       out of bounds.
             */
            const bool bLeftFirst = bLeft && ( !bRight || LeftEntry <= RightEntry );
            if ( bLeft && bRight && InOutWalk.StackSize < LUMEN_PT_BVH_STACK_SIZE )
            {
                BvhStacks[InOutWalk.StackSize * uint( LUMEN_PT_TRACE_GROUP_SIZE ) + gl_LocalInvocationIndex] =
                    bLeftFirst ? Node.RightChild : Node.LeftChild;
                InOutWalk.StackSize += 1u;
            }
            InOutWalk.Reference = bLeftFirst ? Node.LeftChild : Node.RightChild;
            return;
        }
    }
    else if ( InOutWalk.bTransmittance )
    {
        BvhVisitLeafForTransmittance( InOutWalk );
    }
    else
    {
        BvhVisitLeafForHit( InOutWalk );
    }

    if ( InOutWalk.StackSize == 0u )
    {
        InOutWalk.bDone = true;
    }
    if ( !InOutWalk.bDone )
    {
        InOutWalk.StackSize -= 1u;
        InOutWalk.Reference = BvhStacks[InOutWalk.StackSize * uint( LUMEN_PT_TRACE_GROUP_SIZE ) + gl_LocalInvocationIndex];
    }
}

/* */

/**
 * @brief Closest intersection of a ray with the scene.
 */
bool BvhTraceClosest ( const FRay InRay, out FHit OutHit )
{
    FBvhWalk Walk = BvhBeginWalk( InRay, false );
    while ( !Walk.bDone )
    {
        BvhAdvanceWalk( Walk );
    }
    OutHit = Walk.Hit;
    return OutHit.bFound;
}

#endif // LUMEN_PT_SCENE_BVH_GLSL

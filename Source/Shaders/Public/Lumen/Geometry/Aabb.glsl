/**
 * @file Aabb.glsl
 * @brief Ray versus axis-aligned bounding box.
 */

#ifndef LUMEN_GEOMETRY_AABB_GLSL
#define LUMEN_GEOMETRY_AABB_GLSL

/**
 * @brief Slab test over the interval [InTMin, InTMax] that also reports the entry distance along the ray.
 * @details The inverse direction is pre-computed by the caller to avoid division per node visit. Traversal uses the entry to
 * visit the nearer child first, which tightens OutHit.Distance sooner and prunes the far subtree earlier.
 *
 * @return True if the ray intersects the AABB over [InTMin, InTMax]; InOutEntry is then the entry
 *         parameter (clamped below by InTMin), meaningless on a miss.
 */
bool RayAabbIntersectsEntry ( const vec3 InOrigin,
                              const vec3 InInverseDirection,
                              const float InTMin,
                              const float InTMax,
                              const vec3 InBoundsMin,
                              const vec3 InBoundsMax,
                              out float InOutEntry )
{
    const vec3 DistanceToMin = ( InBoundsMin - InOrigin ) * InInverseDirection;
    const vec3 DistanceToMax = ( InBoundsMax - InOrigin ) * InInverseDirection;
    const vec3 Nearest       = min( DistanceToMin, DistanceToMax );
    const vec3 Farthest      = max( DistanceToMin, DistanceToMax );
    const float Entry        = max( max( Nearest.x, Nearest.y ), max( Nearest.z, InTMin ) );
    const float Exit         = min( min( Farthest.x, Farthest.y ), min( Farthest.z, InTMax ) );

    InOutEntry = Entry;
    return Entry <= Exit;
}

#endif // LUMEN_GEOMETRY_AABB_GLSL

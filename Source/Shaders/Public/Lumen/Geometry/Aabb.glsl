/**
 * @file Aabb.glsl
 * @brief Ray versus axis-aligned bounding box.
 */

#ifndef LUMEN_GEOMETRY_AABB_GLSL
#define LUMEN_GEOMETRY_AABB_GLSL

/**
 * @brief Slab test over the interval [InTMin, InTMax].
 * @param InInverseDirection SafeInverse( ray direction ), computed once per ray by the caller: the
 *        inverse is loop invariant and a division per node visit is wasted work.
 */
bool RayIntersectsAabb ( const vec3 InOrigin,
                         const vec3 InInverseDirection,
                         const float InTMin,
                         const float InTMax,
                         const vec3 InBoundsMin,
                         const vec3 InBoundsMax )
{
    const vec3 DistanceToMin = ( InBoundsMin - InOrigin ) * InInverseDirection;
    const vec3 DistanceToMax = ( InBoundsMax - InOrigin ) * InInverseDirection;
    const vec3 Nearest       = min( DistanceToMin, DistanceToMax );
    const vec3 Farthest      = max( DistanceToMin, DistanceToMax );
    const float Entry        = max( max( Nearest.x, Nearest.y ), max( Nearest.z, InTMin ) );
    const float Exit         = min( min( Farthest.x, Farthest.y ), min( Farthest.z, InTMax ) );

    return Entry <= Exit;
}

#endif // LUMEN_GEOMETRY_AABB_GLSL

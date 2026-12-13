/**
 * @file Octahedral.glsl
 * @brief Octahedral mapping of unit vectors to the [-1, 1] square and back.
 */

#ifndef LUMEN_GEOMETRY_OCTAHEDRAL_GLSL
#define LUMEN_GEOMETRY_OCTAHEDRAL_GLSL

/**
 * @brief Sign of each component, with zero counted as positive.
 */
vec2 OctahedralSign ( const vec2 InValue )
{
    return vec2( InValue.x >= 0.0 ? 1.0 : -1.0, InValue.y >= 0.0 ? 1.0 : -1.0 );
}

/* */

/**
 * @brief Encodes a unit vector into two components in [-1, 1].
 */
vec2 OctahedralEncode ( const vec3 InDirection )
{
    const vec3 Projected = InDirection / ( abs( InDirection.x ) + abs( InDirection.y ) + abs( InDirection.z ) );
    if ( Projected.z >= 0.0 )
    {
        return Projected.xy;
    }
    return ( 1.0 - abs( Projected.yx ) ) * OctahedralSign( Projected.xy );
}

/* */

/**
 * @brief Decodes OctahedralEncode back into a unit vector.
 */
vec3 OctahedralDecode ( const vec2 InEncoded )
{
    vec3 Direction = vec3( InEncoded, 1.0 - abs( InEncoded.x ) - abs( InEncoded.y ) );
    if ( Direction.z < 0.0 )
    {
        Direction.xy = ( 1.0 - abs( Direction.yx ) ) * OctahedralSign( Direction.xy );
    }
    return normalize( Direction );
}

#endif // LUMEN_GEOMETRY_OCTAHEDRAL_GLSL

/**
 * @file Pcg.glsl
 * @brief PCG random number generator with an explicit state: no global, every consumer receives the generator.
 */

#ifndef LUMEN_RANDOM_PCG_GLSL
#define LUMEN_RANDOM_PCG_GLSL

/**
 * @struct FRng
 * @brief PCG random number generator state.
 */
struct FRng
{
    uint State;
};

/* */

/**
 * @brief 3D integer hash (Jarzynski and Olano, "Hash Functions for GPU Rendering").
 */
uvec3 PcgHash3 ( const uvec3 InValue )
{
    uvec3 Mixed = InValue * 1664525u + 1013904223u;
    Mixed.x += Mixed.y * Mixed.z;
    Mixed.y += Mixed.z * Mixed.x;
    Mixed.z += Mixed.x * Mixed.y;
    Mixed ^= Mixed >> 16u;
    Mixed.x += Mixed.y * Mixed.z;
    Mixed.y += Mixed.z * Mixed.x;
    Mixed.z += Mixed.x * Mixed.y;
    return Mixed;
}

/* */

/**
 * @brief Creates a generator from a stream key, typically (pixel X, pixel Y, sample index).
 * @details The key is hashed as a whole: neighbouring keys give uncorrelated sequences, and no linear
 *          combination of the key components can make two different keys collide.
 */
FRng RngCreate ( const uvec3 InStreamKey )
{
    FRng Rng;
    Rng.State = PcgHash3( InStreamKey ).x;
    return Rng;
}

/* */

/**
 * @brief PCG-RXS-M-XS 32-bit output over a 32-bit LCG state.
 */
uint RngNextUint ( inout FRng InOutRng )
{
    const uint State = InOutRng.State;
    InOutRng.State   = State * 747796405u + 2891336453u;

    const uint Word = ( ( State >> ( ( State >> 28u ) + 4u ) ) ^ State ) * 277803737u;

    return ( Word >> 22u ) ^ Word;
}

/* */

/**
 * @brief Uniform float in [0, 1) from the 24 high bits of InHash. They fit a float mantissa exactly, so 1.0 is never returned.
 */
float HashToUnitFloat ( const uint InHash )
{
    return float( InHash >> 8u ) * ( 1.0 / 16777216.0 );
}

/* */

/**
 * @brief Two independent-looking uniform floats in [0, 1) from the 24 high bits of each component of InHash.
 */
vec2 HashToUnitFloat2 ( const uvec2 InHash )
{
    return vec2( HashToUnitFloat( InHash.x ), HashToUnitFloat( InHash.y ) );
}

/* */

/**
 * @brief Uniform float in [0, 1). The 24 high bits fit a float mantissa exactly, so 1.0 is never returned.
 */
float RngNextFloat ( inout FRng InOutRng )
{
    return HashToUnitFloat( RngNextUint( InOutRng ) );
}

/* */

/**
 * @brief Returns a random 2D float vector in [0, 1) using two consecutive calls to RngNextFloat.
 */
vec2 RngNextFloat2 ( inout FRng InOutRng )
{
    const float First  = RngNextFloat( InOutRng );
    const float Second = RngNextFloat( InOutRng );
    return vec2( First, Second );
}

#endif // LUMEN_RANDOM_PCG_GLSL

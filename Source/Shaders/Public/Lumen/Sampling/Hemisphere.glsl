/**
 * @file Hemisphere.glsl
 * @brief Hemisphere direction sampling.
 */

#ifndef LUMEN_SAMPLING_HEMISPHERE_GLSL
#define LUMEN_SAMPLING_HEMISPHERE_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Random/Pcg.glsl>

/**
 * @brief Cosine-weighted direction around InNormal (pdf = cos(theta) / pi). InNormal must be normalized.
 *
 * @param InNormal The normal of the hemisphere.
 * @param InOutRng The random number generator state.
 *
 * @return A cosine-weighted direction around InNormal.
 */
vec3 SampleCosineHemisphere ( const vec3 InNormal, inout FRng InOutRng )
{
    const vec2 Random  = RngNextFloat2( InOutRng );
    const float Radius = sqrt( Random.x );
    const float Angle  = LUMEN_TWO_PI * Random.y;
    const float Height = sqrt( max( 1.0 - Random.x, 0.0 ) );

    vec3 Tangent;
    vec3 Bitangent;
    BuildOrthonormalBasis( InNormal, Tangent, Bitangent );

    return Tangent * ( Radius * cos( Angle ) ) + Bitangent * ( Radius * sin( Angle ) ) + InNormal * Height;
}

#endif // LUMEN_SAMPLING_HEMISPHERE_GLSL

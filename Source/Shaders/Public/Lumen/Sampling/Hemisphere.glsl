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
 * @param InPoint Point of the unit square the direction comes from, random or from a fixed pattern.
 *
 * @return A cosine-weighted direction around InNormal.
 */
vec3 CosineHemisphereDirection ( const vec3 InNormal, const vec2 InPoint )
{
    const float Radius = sqrt( InPoint.x );
    const float Angle  = LUMEN_TWO_PI * InPoint.y;
    const float Height = sqrt( max( 1.0 - InPoint.x, 0.0 ) );

    vec3 Tangent;
    vec3 Bitangent;
    BuildOrthonormalBasis( InNormal, Tangent, Bitangent );

    return Tangent * ( Radius * cos( Angle ) ) + Bitangent * ( Radius * sin( Angle ) ) + InNormal * Height;
}

/* */

/**
 * @brief Random CosineHemisphereDirection.
 */
vec3 SampleCosineHemisphere ( const vec3 InNormal, inout FRng InOutRng )
{
    return CosineHemisphereDirection( InNormal, RngNextFloat2( InOutRng ) );
}

#endif // LUMEN_SAMPLING_HEMISPHERE_GLSL

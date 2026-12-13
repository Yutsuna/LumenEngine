/**
 * @file Cone.glsl
 * @brief Uniform direction sampling inside a cone.
 */

#ifndef LUMEN_SAMPLING_CONE_GLSL
#define LUMEN_SAMPLING_CONE_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Random/Pcg.glsl>

/**
 * @brief Uniform direction inside the cone of axis InAxis and half-angle acos( InCosMaxAngle ).
 *
 * @param InAxis The axis of the cone.
 * @param InCosMaxAngle The cosine of the half-angle of the cone.
 * @param InOutRng The random number generator state.
 *
 * @return A uniform direction inside the cone.
 */
vec3 SampleUniformCone ( const vec3 InAxis, const float InCosMaxAngle, inout FRng InOutRng )
{
    const vec2 Random       = RngNextFloat2( InOutRng );
    const float OneMinusCos = Random.x * ( 1.0 - InCosMaxAngle );
    const float CosAngle    = 1.0 - OneMinusCos;
    const float SinAngle    = sqrt( OneMinusCos * ( 2.0 - OneMinusCos ) );
    const float Azimuth     = LUMEN_TWO_PI * Random.y;

    vec3 Tangent;
    vec3 Bitangent;
    BuildOrthonormalBasis( InAxis, Tangent, Bitangent );

    return Tangent * ( cos( Azimuth ) * SinAngle ) + Bitangent * ( sin( Azimuth ) * SinAngle ) + InAxis * CosAngle;
}

#endif // LUMEN_SAMPLING_CONE_GLSL

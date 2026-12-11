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
 * @details The pdf is 1 / ( 2 pi ( 1 - InCosMaxAngle ) ). Sampling is done on ( 1 - cos ) directly, which keeps
 *          full float precision for the very narrow cones (a solar disc is ~1e-5 sr).
 */
vec3 SampleUniformCone ( const vec3 InAxis, const float InCosMaxAngle, inout FRng InOutRng )
{
    const vec2 Random      = RngNextFloat2( InOutRng );
    const float OneMinusCos = Random.x * ( 1.0 - InCosMaxAngle );
    const float CosAngle   = 1.0 - OneMinusCos;
    const float SinAngle   = sqrt( OneMinusCos * ( 2.0 - OneMinusCos ) );
    const float Azimuth    = LUMEN_TWO_PI * Random.y;

    vec3 Tangent;
    vec3 Bitangent;
    BuildOrthonormalBasis( InAxis, Tangent, Bitangent );

    return Tangent * ( cos( Azimuth ) * SinAngle ) + Bitangent * ( sin( Azimuth ) * SinAngle ) + InAxis * CosAngle;
}

#endif // LUMEN_SAMPLING_CONE_GLSL

/**
 * @file Sun.glsl
 * @brief The sun as a uniformly emitting disc at infinity.
 */

#ifndef LUMEN_PT_LIGHTING_SUN_GLSL
#define LUMEN_PT_LIGHTING_SUN_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/PathTracing/Lighting/LightSample.glsl>
#include <Lumen/Random/Pcg.glsl>
#include <Lumen/Sampling/Cone.glsl>

const float SunMinSolidAngle = 1.0e-6;

/**
 * @brief Clamps the sun's solid angle to avoid numerical instability.
 */
float SunSolidAngle ()
{
    return max( Frame.Sun.SolidAngle, SunMinSolidAngle );
}

/* */

/**
 * @brief Radiance of the disc: the perpendicular irradiance spread over the solid angle it covers.
 */
vec3 SunRadiance ()
{
    return Frame.Sun.Irradiance / SunSolidAngle();
}

/* */

/**
 * @brief Checks if the given direction is inside the sun's disc.
 */
bool SunContainsDirection ( const vec3 InDirection )
{
    return dot( InDirection, Frame.Sun.Direction ) > Frame.Sun.CosAngularRadius;
}

/* */

/**
 * @brief Density, per unit of solid angle, with which SampleSun draws a direction inside the disc.
 */
float SunPdf ()
{
    return 1.0 / SunSolidAngle();
}

/* */

/**
 * @brief Samples the disc uniformly in solid angle. The contribution of a diffuse surface is then exactly
 *        Irradiance * cos( theta ) * Brdf.
 */
bool SampleSun ( inout FRng InOutRng, out FLightSample OutSample )
{
    OutSample = MakeEmptyLightSample();
    if ( MaxComponent( Frame.Sun.Irradiance ) <= 0.0 )
    {
        return false;
    }

    OutSample.Direction = SampleUniformCone( Frame.Sun.Direction, Frame.Sun.CosAngularRadius, InOutRng );
    OutSample.Distance  = LUMEN_FAR_DISTANCE;
    OutSample.Radiance  = SunRadiance();
    OutSample.Pdf       = SunPdf();
    return true;
}

#endif // LUMEN_PT_LIGHTING_SUN_GLSL

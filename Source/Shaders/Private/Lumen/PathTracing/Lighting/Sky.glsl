/**
 * @file Sky.glsl
 * @brief Radiance seen by rays that leave the scene.
 */

#ifndef LUMEN_PT_LIGHTING_SKY_GLSL
#define LUMEN_PT_LIGHTING_SKY_GLSL

#include <Lumen/Core/Math.glsl>
#include <Lumen/PathTracing/Lighting/Clouds.glsl>
#include <Lumen/PathTracing/Lighting/Sun.glsl>

const float SkyZenithExponent = 0.6;
const float SkyGroundExponent = 0.5;

/**
 * @brief Gradient from the horizon to the zenith above it, and from the horizon to the ground below it.
 */
vec3 SkyGradient ( const vec3 InDirection )
{
    if ( InDirection.y >= 0.0 )
    {
        return mix( Frame.Sky.HorizonRadiance, Frame.Sky.ZenithRadiance, pow( Saturate( InDirection.y ), SkyZenithExponent ) );
    }
    const vec3 GroundRadiance = Frame.Sky.HorizonRadiance * Frame.Sky.GroundScale;
    return mix( Frame.Sky.HorizonRadiance, GroundRadiance, pow( Saturate( -InDirection.y ), SkyGroundExponent ) );
}

/* */

/**
 * @brief Sky radiance along a ray: gradient, clouds over it, then the sun disc behind the clouds.
 * @param InConeAngle Width of what the ray stands for (CloudsOpacity).
 * @param InSunDiscWeight Share of the disc that this ray accounts for: 1 when nothing else samples the sun,
 *        the multiple importance sampling weight when next-event estimation also did, 0 when the sun is
 *        accounted for in another way. Every caller passes it explicitly so the sun is never counted twice.
 */
vec3 SkyRadiance ( const vec3 InOrigin, const vec3 InDirection, const float InConeAngle, const float InSunDiscWeight )
{
    const float Opacity = CloudsOpacity( InOrigin, InDirection, InConeAngle );
    vec3 Radiance       = mix( SkyGradient( InDirection ), CloudsRadiance( InDirection, Opacity ), Opacity );
    if ( InSunDiscWeight > 0.0 && SunContainsDirection( InDirection ) )
    {
        Radiance += SunRadiance() * ( ( 1.0 - Opacity ) * InSunDiscWeight );
    }
    return Radiance;
}

#endif // LUMEN_PT_LIGHTING_SKY_GLSL

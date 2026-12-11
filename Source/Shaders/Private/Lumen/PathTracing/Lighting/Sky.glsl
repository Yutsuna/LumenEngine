/**
 * @file Sky.glsl
 * @brief Radiance seen by rays that leave the scene.
 */

#ifndef LUMEN_PT_LIGHTING_SKY_GLSL
#define LUMEN_PT_LIGHTING_SKY_GLSL

#include <Lumen/Core/Math.glsl>
#include <Lumen/PathTracing/Layout/FrameParams.glsl>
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
    return mix( Frame.Sky.HorizonRadiance, Frame.Sky.GroundRadiance, pow( Saturate( -InDirection.y ), SkyGroundExponent ) );
}

/* */

/**
 * @brief Sky radiance along a ray: gradient, clouds over it, then the sun disc behind the clouds.
 * @param InIncludeSunDisc Whether the disc is part of the answer. It must be false after a diffuse bounce, where
 *        next-event estimation already accounted for the sun: adding it here would count it twice.
 */
vec3 SkyRadiance ( const vec3 InOrigin, const vec3 InDirection, const bool InIncludeSunDisc )
{
    const float Opacity = CloudsOpacity( InOrigin, InDirection );
    vec3 Radiance       = mix( SkyGradient( InDirection ), CloudsRadiance( InDirection ), Opacity );
    if ( InIncludeSunDisc && SunContainsDirection( InDirection ) )
    {
        Radiance += SunRadiance() * ( 1.0 - Opacity );
    }
    return Radiance;
}

#endif // LUMEN_PT_LIGHTING_SKY_GLSL

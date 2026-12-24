/**
 * @file ShownLighting.glsl
 * @brief Lighting as the denoiser and the image store it: radiance over albedo, with what is known of its noise.
 */

#ifndef LUMEN_PT_STORAGE_SHOWN_LIGHTING_GLSL
#define LUMEN_PT_STORAGE_SHOWN_LIGHTING_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Core/Math.glsl>

/** Fourth component of a texel without lighting. */
const float LightingEmpty = -60000.0;
/** Largest lighting stored in a half float (the maximum is 65504). */
const float LightingMaxStored = 65000.0;
/** Below this many samples the noise is measured across neighbours instead of over time. */
const float LightingKnownNoiseCount = 4.0;
/** Smallest magnitude of a deviation marked as not known. */
const float LightingMinUnknownDeviation = 1.0e-6;
/** Steps a component of an albedo texel is stored in. */
const float AlbedoSteps = 255.0;
/** Bits stored beside the albedo: ShowsSharpLights and FPrimarySurface.bThrough. */
const uint PrimaryFlagSharpLights = 1u;
const uint PrimaryFlagThrough     = 2u;
/** Scales an albedo may be stored at: AlbedoScalesPerOctave of them halve it. */
const float AlbedoMaxScale        = 63.0;
const float AlbedoScalesPerOctave = 10.0;

/**
 * @brief Texel of the albedo texture: colour relative to a scale, then two bits of flags and the scale.
 * @details A surface seen at a grazing angle has a small albedo, which steps of 1/255 would band: the scale keeps the
 *          largest component near one. The first step is the smallest value, since lighting is divided by it.
 */
vec4 PackAlbedo ( const vec3 InAlbedo, const uint InFlags )
{
    const float Largest = MaxComponent( InAlbedo );
    const float Scale = clamp( floor( -log2( max( Largest, LUMEN_NEARLY_ZERO ) ) * AlbedoScalesPerOctave ), 0.0, AlbedoMaxScale );
    const vec3 Colour = Saturate( InAlbedo * exp2( Scale / AlbedoScalesPerOctave ) );
    return vec4( max( floor( Colour * AlbedoSteps + 0.5 ), 1.0 ), float( InFlags | ( uint( Scale ) << 2u ) ) ) / AlbedoSteps;
}

/* */

uint UnpackAlbedoAlpha ( const vec4 InTexel )
{
    return uint( InTexel.a * AlbedoSteps + 0.5 );
}

/* */

vec3 UnpackAlbedo ( const vec4 InTexel )
{
    const uint Packed = UnpackAlbedoAlpha( InTexel );
    return InTexel.rgb * exp2( -float( Packed >> 2u ) / AlbedoScalesPerOctave );
}

/* */

uint UnpackAlbedoFlags ( const vec4 InTexel )
{
    return UnpackAlbedoAlpha( InTexel ) & 3u;
}

/* */

/**
 * @brief Texel without lighting.
 */
vec4 MakeEmptyLighting ()
{
    return vec4( 0.0, 0.0, 0.0, LightingEmpty );
}

/* */

/**
 * @brief Texel holding InLighting capped to half float range, with InDeviation as stored in alpha (sign convention left to the
 * caller).
 */
vec4 MakeCappedLighting ( const vec3 InLighting, const float InDeviation )
{
    return vec4( min( InLighting, vec3( LightingMaxStored ) ), InDeviation );
}

/* */

/**
 * @brief Texel holding a lighting whose estimate deviates by InDeviation, after InCount samples.
 */
vec4 MakeLighting ( const vec3 InLighting, const float InDeviation, const float InCount )
{
    const bool bKnownNoise = InCount >= LightingKnownNoiseCount;
    return MakeCappedLighting( InLighting, bKnownNoise ? InDeviation : -max( InDeviation, LightingMinUnknownDeviation ) );
}

/* */

/**
 * @brief Whether a texel holds lighting.
 */
bool HasLighting ( const vec4 InTexel )
{
    return InTexel.a > LightingEmpty;
}

#endif // LUMEN_PT_STORAGE_SHOWN_LIGHTING_GLSL

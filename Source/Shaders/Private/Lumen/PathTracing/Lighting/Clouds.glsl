/**
 * @file Clouds.glsl
 * @brief Analytic cloud layer: a noise-driven opacity on a horizontal slab, shaded by the sun.
 * @details This is a coverage mask, not a volume: clouds neither cast shadows nor scatter light inside.
 */

#ifndef LUMEN_PT_LIGHTING_CLOUDS_GLSL
#define LUMEN_PT_LIGHTING_CLOUDS_GLSL

#include <Lumen/Core/Math.glsl>
#include <Lumen/Noise/ValueNoise.glsl>
#include <Lumen/PathTracing/Layout/FrameParams.glsl>

/** Metres covered by one cell of the base noise octave. */
const float CloudsMetresPerCell = 250.0;

/** Cells after which the base octave repeats. */
const float CloudsBasePeriodCells = 16.0;

/**
 * Metres after which the whole pattern repeats. The CPU must wrap FCloudParams.WindOffset by a multiple
 * of this value, otherwise the layer pops when the offset wraps.
 */
const float CloudsTileMetres = CloudsBasePeriodCells * CloudsMetresPerCell;

const float CloudsMinElevation      = 0.02; /**< Rays flatter than this never reach the layer. */
const float CloudsEdgeSoftness      = 0.25;
const float CloudsOpacityFloor      = 0.55;
const float CloudsOpacityDensityGain = 0.45;
const float CloudsNightAlbedo       = 0.04;
const float CloudsDayAlbedo         = 0.95;
const float CloudsSunAlignmentBase  = 0.55;
const float CloudsSunAlignmentGain  = 0.45;
const float CloudsSunGlow           = 0.15;

/* */

/**
 * @brief Opacity of the layer seen along InDirection from InOrigin, in [0, 1].
 */
float CloudsOpacity ( const vec3 InOrigin, const vec3 InDirection )
{
    if ( Frame.Clouds.Coverage <= 0.0 || Frame.Clouds.Density <= 0.0 )
    {
        return 0.0;
    }
    if ( InDirection.y < CloudsMinElevation )
    {
        return 0.0;
    }

    const float DistanceToBase = ( Frame.Clouds.Altitude - InOrigin.y ) / InDirection.y;
    const float DistanceToTop  = ( Frame.Clouds.Altitude + Frame.Clouds.Thickness - InOrigin.y ) / InDirection.y;
    const float DistanceToMid  = max( 0.5 * ( DistanceToBase + DistanceToTop ), 0.0 );
    const vec3 MidPoint        = InOrigin + InDirection * DistanceToMid;

    const vec2 NoiseCoordinate = ( MidPoint.xz + vec2( Frame.Clouds.WindOffset ) ) / CloudsMetresPerCell
                               + vec2( Frame.Clouds.SeedOffset );
    const float Noise     = FbmValueNoiseTiled( NoiseCoordinate, CloudsBasePeriodCells );
    const float Threshold = 1.0 - Frame.Clouds.Coverage;
    const float Mask      = smoothstep( Threshold, Threshold + CloudsEdgeSoftness, Noise );
    return Saturate( Mask * ( CloudsOpacityFloor + CloudsOpacityDensityGain * Frame.Clouds.Density ) );
}

/* */

/**
 * @brief Radiance of the cloud itself: dark at night, bright by day, brighter toward the sun.
 */
vec3 CloudsRadiance ( const vec3 InDirection )
{
    const float SunBrightness = Saturate( dot( Frame.Sun.Irradiance, vec3( 1.0 / 3.0 ) ) );
    const float SunAlignment  = Cube( max( dot( InDirection, Frame.Sun.Direction ), 0.0 ) );
    const vec3 Albedo         = mix( vec3( CloudsNightAlbedo ), vec3( CloudsDayAlbedo ), SunBrightness );
    return Albedo * ( CloudsSunAlignmentBase + CloudsSunAlignmentGain * SunAlignment )
         + Frame.Sun.Irradiance * ( SunAlignment * CloudsSunGlow );
}

#endif // LUMEN_PT_LIGHTING_CLOUDS_GLSL

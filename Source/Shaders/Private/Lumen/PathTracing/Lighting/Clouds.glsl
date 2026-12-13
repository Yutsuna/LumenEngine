/**
 * @file Clouds.glsl
 * @brief Analytic cloud layer: a domain-warped noise coverage on a horizontal slab, with an optical-depth
 *        opacity and a sun-and-sky shading.
 * @details This is a coverage mask, not a volume: the slab is evaluated once at its mid-height, so clouds
 *          shadow the sun (through next-event estimation) but do not scatter light inside themselves.
 */

#ifndef LUMEN_PT_LIGHTING_CLOUDS_GLSL
#define LUMEN_PT_LIGHTING_CLOUDS_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Noise/GradientNoise.glsl>

/** Metres covered by one cell of the base noise octave. */
const float CloudsMetresPerCell = 500.0;

/** Cells after which the base octave repeats. */
const float CloudsBasePeriodCells = 8.0;

/**
 * Metres after which the whole pattern repeats. The CPU must wrap FCloudParams.WindOffset by a multiple
 * of this value, otherwise the layer pops when the offset wraps.
 */
const float CloudsTileMetres = CloudsBasePeriodCells * CloudsMetresPerCell;

const float CloudsMinElevation       = 0.02;  /**< Rays flatter than this never reach the layer. */
const float CloudsHorizonFadeEnd     = 0.15;  /**< Elevation (sine) above which the layer is fully visible. */
const float CloudsMaxSlantFactor     = 8.0;   /**< Bound on the slab path length, in slab thicknesses. */
const float CloudsLogisticSlope      = 1.702; /**< Logistic approximation of the standard normal CDF. */
const float CloudsEdgeSoftness       = 0.2;   /**< Width of the cloud edge, in covered-fraction units. */
const float CloudsExtinctionPerMetre = 2.5e-3;
const float CloudsAlbedo             = 0.9;
const float CloudsSunWrap            = 0.2; /**< Keeps the layer lit while the sun nears the horizon. */
const float CloudsPhaseBase          = 1.2;
const float CloudsPhaseGlow          = 1.6; /**< Forward-scattering lining around the sun. */
const float CloudsPhaseExponent      = 8.0;
const float CloudsDenseShadowing     = 0.65; /**< Sunlight kept by the shaded core of an opaque cloud. */

/* */

/**
 * @brief Covered share of the layer seen along InDirection from InOrigin, in [0, 1], before extinction.
 * @details The warped noise is standardised and mapped through the normal CDF, so the fraction of the sky
 *          that is covered matches Frame.Clouds.Coverage whatever the noise statistics.
 */
float CloudsCoverageMask ( const vec3 InOrigin, const vec3 InDirection )
{
    const float DistanceToBase = ( Frame.Clouds.Altitude - InOrigin.y ) / InDirection.y;
    const float DistanceToTop  = ( Frame.Clouds.Altitude + Frame.Clouds.Thickness - InOrigin.y ) / InDirection.y;
    const float DistanceToMid  = max( 0.5 * ( DistanceToBase + DistanceToTop ), 0.0 );
    const vec3 MidPoint        = InOrigin + InDirection * DistanceToMid;

    const vec2 NoiseCoordinate =
        ( MidPoint.xz + vec2( Frame.Clouds.WindOffset ) ) / CloudsMetresPerCell + vec2( Frame.Clouds.SeedOffset );
    const float Standardised = WarpedGradientNoiseTiled( NoiseCoordinate, CloudsBasePeriodCells ) / WarpedGradientNoiseDeviation;
    const float CoveredRank  = 1.0 / ( 1.0 + exp( -CloudsLogisticSlope * Standardised ) );
    const float Threshold    = 1.0 - Frame.Clouds.Coverage;
    return smoothstep( Threshold - 0.5 * CloudsEdgeSoftness, Threshold + 0.5 * CloudsEdgeSoftness, CoveredRank );
}

/* */

/**
 * @brief Opacity of the layer seen along InDirection from InOrigin, in [0, 1].
 * @details Beer-Lambert over the slanted slab path, faded out near the horizon where the noise would alias.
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

    const float Mask = CloudsCoverageMask( InOrigin, InDirection );
    if ( Mask <= 0.0 )
    {
        return 0.0;
    }
    const float SlantFactor  = min( 1.0 / InDirection.y, CloudsMaxSlantFactor );
    const float OpticalDepth = CloudsExtinctionPerMetre * Frame.Clouds.Density * Mask * Frame.Clouds.Thickness * SlantFactor;
    const float HorizonFade  = smoothstep( CloudsMinElevation, CloudsHorizonFadeEnd, InDirection.y );
    return ( 1.0 - exp( -OpticalDepth ) ) * HorizonFade;
}

/* */

/**
 * @brief Radiance of the cloud seen along InDirection with opacity InOpacity.
 * @details Sunlight reflected like a bright diffuser (same scale as the sun on a white ground), boosted by a
 *          forward-scattering lobe around the sun and dimmed in the dense core, plus the sky dome as ambient.
 *          At night the sun term vanishes and the layer takes the dark sky radiance.
 */
vec3 CloudsRadiance ( const vec3 InDirection, const float InOpacity )
{
    const float SunHeight    = max( Frame.Sun.Direction.y + CloudsSunWrap, 0.0 ) / ( 1.0 + CloudsSunWrap );
    const float SunAlignment = pow( max( dot( InDirection, Frame.Sun.Direction ), 0.0 ), CloudsPhaseExponent );
    const float Phase        = CloudsPhaseBase + CloudsPhaseGlow * SunAlignment;
    const float SelfShadow   = mix( 1.0, CloudsDenseShadowing, InOpacity );
    const vec3 SunLight      = Frame.Sun.Irradiance * ( SunHeight * LUMEN_INV_PI * Phase * SelfShadow );
    return CloudsAlbedo * ( SunLight + Frame.Sky.ZenithRadiance );
}

#endif // LUMEN_PT_LIGHTING_CLOUDS_GLSL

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
#include <Lumen/PathTracing/Integrator/Camera.glsl>
#include <Lumen/PathTracing/Lighting/CloudNoise.glsl>

/** Metres covered by one cell of the base noise octave. */
const float CloudsMetresPerCell = 500.0;

/**
 * Metres after which the whole pattern repeats. The CPU must wrap FCloudParams.WindOffset by a multiple
 * of this value, otherwise the layer pops when the offset wraps.
 */
const float CloudsTileMetres = CloudsBasePeriodCells * CloudsMetresPerCell;

const float CloudsMinElevation       = 0.02; /**< Rays flatter than this never reach the layer. */
const float CloudsHorizonFadeEnd     = 0.15; /**< Elevation (sine) above which the layer is fully visible. */
const float CloudsMaxSlantFactor     = 8.0;  /**< Bound on the slab path length, in slab thicknesses. */
const float CloudsEdgeSoftness       = 0.2;  /**< Width of the cloud edge, in covered-fraction units. */
const float CloudsExtinctionPerMetre = 2.5e-3;
const float CloudsAlbedo             = 0.9;
const float CloudsSunWrap            = 0.2; /**< Keeps the layer lit while the sun nears the horizon. */
const float CloudsPhaseBase          = 1.2;
const float CloudsPhaseGlow          = 1.6; /**< Forward-scattering lining around the sun. */
const float CloudsPhaseExponent      = 8.0;
const float CloudsDenseShadowing     = 0.65; /**< Sunlight kept by the shaded core of an opaque cloud. */
const int CloudsFootprintReads       = 4;    /**< Places read across a pixel that one ray stands for. */
const int CloudsWideReads            = 16;   /**< Places read across a wider cone, such as that of a mirror. */
const float CloudsGoldenRatio        = 0.618034;
const float CloudsWideFootprints     = 1.5; /**< Cones wider than this many pixels are wide. */

/* */

/**
 * @brief Opacity of the layer at one place, in [0, 1]: Beer-Lambert over the slanted slab path.
 * @param InTilePosition Place on the layer, in tiles.
 * @param InSlantFactor Length of the path through the slab, in slab thicknesses.
 */
float CloudsOpacityAt ( const vec2 InTilePosition, const float InSlantFactor )
{
    const float Rank      = textureLod( CloudNoise, InTilePosition, 0.0 ).r;
    const float Threshold = 1.0 - Frame.Clouds.Coverage;
    const float Mask      = smoothstep( Threshold - 0.5 * CloudsEdgeSoftness, Threshold + 0.5 * CloudsEdgeSoftness, Rank );
    return 1.0 - exp( -CloudsExtinctionPerMetre * Frame.Clouds.Density * Mask * Frame.Clouds.Thickness * InSlantFactor );
}

/* */

/**
 * @brief Opacity of the layer seen along InDirection from InOrigin, in [0, 1].
 * @details Faded out near the horizon, where the noise would alias.
 * @param InConeAngle Width of what the ray stands for, at a distance of one: the layer is averaged over it. 0 for one ray
 *        among many, whose average does the same.
 */
float CloudsOpacity ( const vec3 InOrigin, const vec3 InDirection, const float InConeAngle )
{
    if ( Frame.Clouds.Coverage <= 0.0 || Frame.Clouds.Density <= 0.0 || InDirection.y < CloudsMinElevation )
    {
        return 0.0;
    }

    const float MiddleHeight = Frame.Clouds.Altitude + 0.5 * Frame.Clouds.Thickness;
    const float Distance     = max( ( MiddleHeight - InOrigin.y ) / InDirection.y, 0.0 );
    const vec2 Metres        = InOrigin.xz + InDirection.xz * Distance + vec2( Frame.Clouds.WindOffset );
    const vec2 Middle        = Metres / CloudsTileMetres + vec2( Frame.Clouds.SeedOffset ) / CloudsBasePeriodCells;
    const float SlantFactor  = min( 1.0 / InDirection.y, CloudsMaxSlantFactor );
    const float HorizonFade  = smoothstep( CloudsMinElevation, CloudsHorizonFadeEnd, InDirection.y );
    if ( InConeAngle <= 0.0 )
    {
        return CloudsOpacityAt( Middle, SlantFactor ) * HorizonFade;
    }

    /**
     * INFO: Near the horizon a pixel covers a strip of the layer, many times longer than wide. The average is taken over
     *       opacities: averaging the noise first would erase the clouds smaller than the strip.
     */
    const float Width = Distance * InConeAngle / CloudsTileMetres;
    const vec2 Away   = InDirection.xz * inversesqrt( max( dot( InDirection.xz, InDirection.xz ), LUMEN_NEARLY_ZERO ) );
    const vec2 StepX  = vec2( -Away.y, Away.x ) * Width;
    const vec2 StepY  = Away * ( Width / InDirection.y );
    const int Reads   = InConeAngle > CloudsWideFootprints * PixelFootprint() ? CloudsWideReads : CloudsFootprintReads;
    float Opacity     = 0.0;
    for ( int Read = 0; Read < Reads; Read++ )
    {
        const float Order = float( Read ) + 0.5;
        const vec2 Place  = vec2( fract( Order * CloudsGoldenRatio ), Order / float( Reads ) ) - 0.5;
        Opacity += CloudsOpacityAt( Middle + StepX * Place.x + StepY * Place.y, SlantFactor );
    }
    return Opacity * HorizonFade / float( Reads );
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

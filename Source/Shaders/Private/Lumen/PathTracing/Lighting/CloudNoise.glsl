/**
 * @file CloudNoise.glsl
 * @brief Noise the cloud layer is made of, evaluated exactly. One period of it is baked once (CloudNoise.comp),
 *        because a ray toward the sky or the sun would otherwise spend more on the clouds than on the scene.
 */

#ifndef LUMEN_PT_LIGHTING_CLOUD_NOISE_GLSL
#define LUMEN_PT_LIGHTING_CLOUD_NOISE_GLSL

#include <Lumen/Noise/GradientNoise.glsl>

/** Cells after which the base octave repeats. */
const float CloudsBasePeriodCells = 8.0;

/** Logistic approximation of the standard normal CDF. */
const float CloudsLogisticSlope = 1.702;

/**
 * @brief Share of the layer whose noise is lower than at a position given in cells, in [0, 1].
 */
float EvaluateCloudRank ( const vec2 InCells )
{
    const float Standardised = WarpedGradientNoiseTiled( InCells, CloudsBasePeriodCells ) / WarpedGradientNoiseDeviation;
    return 1.0 / ( 1.0 + exp( -CloudsLogisticSlope * Standardised ) );
}

#endif // LUMEN_PT_LIGHTING_CLOUD_NOISE_GLSL

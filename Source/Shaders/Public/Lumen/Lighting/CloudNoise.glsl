/**
 * @file CloudNoise.glsl
 * @brief Noise the cloud layer is made of, evaluated exactly. One period of it is baked once by each technique,
 *        because a ray toward the sky or the sun would otherwise spend more on the clouds than on the scene.
 */

#ifndef LUMEN_LIGHTING_CLOUD_NOISE_GLSL
#define LUMEN_LIGHTING_CLOUD_NOISE_GLSL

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

/* */

/**
 * @brief EvaluateCloudRank over one period: the texel of a baked noise texture is read at its own place in [0, 1].
 */
float EvaluateCloudRankInPeriod ( const vec2 InPeriod )
{
    return EvaluateCloudRank( InPeriod * CloudsBasePeriodCells );
}

#endif // LUMEN_LIGHTING_CLOUD_NOISE_GLSL

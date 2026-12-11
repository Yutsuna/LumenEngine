/**
 * @file LightSample.glsl
 * @brief Result of sampling a light source from a shading point.
 */

#ifndef LUMEN_PT_LIGHTING_LIGHT_SAMPLE_GLSL
#define LUMEN_PT_LIGHTING_LIGHT_SAMPLE_GLSL

/**
 * @struct FLightSample
 * @brief One light sample. The estimator of the reflected radiance is
 *        Brdf * Radiance * cos( theta surface ) * InversePdf
 *        for every kind of light, so the caller never needs to know which light produced the sample.
 */
struct FLightSample
{
    vec3 Direction;   /**< Unit vector from the shading point toward the light. */
    float Distance;   /**< Distance to the sampled point. */
    vec3 Radiance;    /**< Radiance emitted toward the shading point. */
    float InversePdf; /**< 1 / pdf, the pdf being expressed per unit of solid angle. */
};

/* */

/**
 * @brief Creates an empty light sample.
 */
FLightSample MakeEmptyLightSample ()
{
    FLightSample Sample;
    Sample.Direction  = vec3( 0.0, 1.0, 0.0 );
    Sample.Distance   = 0.0;
    Sample.Radiance   = vec3( 0.0 );
    Sample.InversePdf = 0.0;
    return Sample;
}

#endif // LUMEN_PT_LIGHTING_LIGHT_SAMPLE_GLSL

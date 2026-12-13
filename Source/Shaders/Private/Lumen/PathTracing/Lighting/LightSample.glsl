/**
 * @file LightSample.glsl
 * @brief Result of sampling a light source from a shading point.
 */

#ifndef LUMEN_PT_LIGHTING_LIGHT_SAMPLE_GLSL
#define LUMEN_PT_LIGHTING_LIGHT_SAMPLE_GLSL

/**
 * @struct FLightSample
 * @brief One direction toward a light, the radiance it carries and the density it was drawn with.
 */
struct FLightSample
{
    vec3 Direction; /**< Unit vector from the shading point toward the light. */
    float Distance; /**< Distance to the sampled point. */
    vec3 Radiance;  /**< Radiance emitted toward the shading point. */
    float Pdf;      /**< Density of Direction per unit of solid angle. */
};

/* */

/**
 * @brief Returns a light sample that contributes nothing.
 */
FLightSample MakeEmptyLightSample ()
{
    FLightSample Sample;
    Sample.Direction = vec3( 0.0, 1.0, 0.0 );
    Sample.Distance  = 0.0;
    Sample.Radiance  = vec3( 0.0 );
    Sample.Pdf       = 0.0;
    return Sample;
}

/* */

/**
 * @brief Power heuristic (exponent 2) weight of the strategy with density InPdf against InOtherPdf.
 */
float PowerHeuristic ( const float InPdf, const float InOtherPdf )
{
    const float Squared      = InPdf * InPdf;
    const float OtherSquared = InOtherPdf * InOtherPdf;
    return Squared + OtherSquared > 0.0 ? Squared / ( Squared + OtherSquared ) : 0.0;
}

#endif // LUMEN_PT_LIGHTING_LIGHT_SAMPLE_GLSL

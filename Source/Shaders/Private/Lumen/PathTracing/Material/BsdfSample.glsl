/**
 * @file BsdfSample.glsl
 * @brief Result of importance-sampling a surface.
 */

#ifndef LUMEN_PT_MATERIAL_BSDF_SAMPLE_GLSL
#define LUMEN_PT_MATERIAL_BSDF_SAMPLE_GLSL

/**
 * @struct FBsdfSample
 * @brief Outcome of sampling the surface.
 * @details Weight is the throughput factor f cos / pdf. Pdf is the solid-angle density with which the
 *          non-delta lobes produce Direction, the quantity multiple importance sampling compares against
 *          light sampling; it is zero for a delta lobe (smooth glass), which light sampling cannot reach.
 */
struct FBsdfSample
{
    vec3 Direction;     /**< Unit direction of the scattered ray. */
    vec3 Weight;        /**< f cos / pdf. */
    float Pdf;          /**< Solid-angle pdf of the non-delta lobes; 0 for a delta lobe. */
    bool bDelta;        /**< The direction comes from a delta lobe. */
    bool bTransmission; /**< The direction crosses the surface. */
    bool bValid;        /**< Whether the sampled direction is valid. */
};

/* */

/**
 * @brief Returns an invalid BSDF sample.
 */
FBsdfSample MakeInvalidBsdfSample ()
{
    FBsdfSample Sample;
    Sample.Direction     = vec3( 0.0, 1.0, 0.0 );
    Sample.Weight        = vec3( 0.0 );
    Sample.Pdf           = 0.0;
    Sample.bDelta        = false;
    Sample.bTransmission = false;
    Sample.bValid        = false;
    return Sample;
}

#endif // LUMEN_PT_MATERIAL_BSDF_SAMPLE_GLSL

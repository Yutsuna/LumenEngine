/**
 * @file BsdfSample.glsl
 * @brief Result of importance-sampling a surface.
 */

#ifndef LUMEN_PT_MATERIAL_BSDF_SAMPLE_GLSL
#define LUMEN_PT_MATERIAL_BSDF_SAMPLE_GLSL

/**
 * @struct FBsdfSample
 * @brief Outcome of sampling the surface.
 */
struct FBsdfSample
{
    vec3 Direction; /**< Direction of the sampled lobe. */
    vec3 Weight;    /**< Weight of the sampled lobe. */
    bool bSpecular; /**< Tells that the lobe is not covered by next-event estimation. */
    bool bValid;    /**< Whether the sampled direction is valid. */
};

/* */

/**
 * @brief Returns an invalid BSDF sample.
 */
FBsdfSample MakeInvalidBsdfSample ()
{
    FBsdfSample Sample;
    Sample.Direction = vec3( 0.0, 1.0, 0.0 );
    Sample.Weight    = vec3( 0.0 );
    Sample.bSpecular = false;
    Sample.bValid    = false;
    return Sample;
}

#endif // LUMEN_PT_MATERIAL_BSDF_SAMPLE_GLSL

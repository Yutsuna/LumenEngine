/**
 * @file BsdfSample.glsl
 * @brief Result of importance-sampling a surface.
 */

#ifndef LUMEN_PT_MATERIAL_BSDF_SAMPLE_GLSL
#define LUMEN_PT_MATERIAL_BSDF_SAMPLE_GLSL

/**
 * Outcome of sampling the surface. Weight multiplies the path throughput. bSpecular tells the integrator that
 * the lobe is not covered by next-event estimation: emission and the sun disc must be counted if the next
 * segment hits them. bValid is false when the sampled direction is unusable (below the surface, wrong side).
 */
struct FBsdfSample
{
    vec3 Direction;
    vec3 Weight;
    bool bSpecular;
    bool bValid;
};

/* */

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

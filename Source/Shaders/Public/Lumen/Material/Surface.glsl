/**
 * @file Surface.glsl
 * @brief Surface description: the 48 bytes the CPU writes, and what the shading code consumes.
 */

#ifndef LUMEN_MATERIAL_SURFACE_GLSL
#define LUMEN_MATERIAL_SURFACE_GLSL

/**
 * @struct FPackedSurface
 * @brief Principled surface as stored by the CPU, 48 bytes (std140 and std430).
 */
struct FPackedSurface
{
    vec3 BaseColor;
    float Metallic;
    vec3 Emission;
    float EmissionStrength;
    float Roughness;
    float Transmission;
    float Ior;
    float Clearcoat;
};

/**
 * @struct FSurface
 * @brief Surface description as the shading code consumes it.
 */
struct FSurface
{
    vec3 BaseColor;
    float Metallic;
    float Roughness;
    float Transmission;
    float Ior;
    float Clearcoat;
    vec3 EmittedRadiance;
};

/* */

/**
 * @brief Surface the shading code consumes, from its stored form.
 */
FSurface UnpackSurface ( const FPackedSurface InPacked )
{
    FSurface Surface;
    Surface.BaseColor       = InPacked.BaseColor;
    Surface.Metallic        = InPacked.Metallic;
    Surface.Roughness       = InPacked.Roughness;
    Surface.Transmission    = InPacked.Transmission;
    Surface.Ior             = InPacked.Ior;
    Surface.Clearcoat       = InPacked.Clearcoat;
    Surface.EmittedRadiance = InPacked.Emission * InPacked.EmissionStrength;
    return Surface;
}

#endif // LUMEN_MATERIAL_SURFACE_GLSL

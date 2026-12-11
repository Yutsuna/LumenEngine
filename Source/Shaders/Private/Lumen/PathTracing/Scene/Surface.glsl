/**
 * @file Surface.glsl
 * @brief Surface description as the shading code consumes it.
 */

#ifndef LUMEN_PT_SCENE_SURFACE_GLSL
#define LUMEN_PT_SCENE_SURFACE_GLSL

#include <Lumen/PathTracing/Layout/SceneBuffers.glsl>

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
 * @brief Loads a surface from the packed surface buffer.
 */
FSurface LoadSurface ( const uint InIndex )
{
    const FPackedSurface Packed = LoadPackedSurface( InIndex );

    FSurface Surface;
    Surface.BaseColor       = Packed.BaseColor;
    Surface.Metallic        = Packed.Metallic;
    Surface.Roughness       = Packed.Roughness;
    Surface.Transmission    = Packed.Transmission;
    Surface.Ior             = Packed.Ior;
    Surface.Clearcoat       = Packed.Clearcoat;
    Surface.EmittedRadiance = Packed.Emission * Packed.EmissionStrength;
    return Surface;
}

#endif // LUMEN_PT_SCENE_SURFACE_GLSL

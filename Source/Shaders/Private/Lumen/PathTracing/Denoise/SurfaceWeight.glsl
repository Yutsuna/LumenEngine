/**
 * @file SurfaceWeight.glsl
 * @brief How much two pixels show the same surface, for the filters that blend their lighting.
 */

#ifndef LUMEN_PT_DENOISE_SURFACE_WEIGHT_GLSL
#define LUMEN_PT_DENOISE_SURFACE_WEIGHT_GLSL

#include <Lumen/Core/Math.glsl>

/**
 * @brief Weight falling with the angle between two normals: its cosine to the power 32.
 */
float NormalWeight ( const vec3 InLeft, const vec3 InRight )
{
    const float Power2  = Square( max( dot( InLeft, InRight ), 0.0 ) );
    const float Power4  = Power2 * Power2;
    const float Power8  = Power4 * Power4;
    const float Power16 = Power8 * Power8;
    return Power16 * Power16;
}

#endif // LUMEN_PT_DENOISE_SURFACE_WEIGHT_GLSL

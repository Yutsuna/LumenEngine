/**
 * @file Tonemap.glsl
 * @brief Display-referred tone mapping operators. Input is linear scene radiance, output is linear [0, 1].
 */

#ifndef LUMEN_COLOR_TONEMAP_GLSL
#define LUMEN_COLOR_TONEMAP_GLSL

#include <Lumen/Core/Math.glsl>

/**
 * @brief ACES filmic curve, Narkowicz fit.
 */
vec3 TonemapAces ( const vec3 InRadiance )
{
    const vec3 Numerator   = InRadiance * ( 2.51 * InRadiance + 0.03 );
    const vec3 Denominator = InRadiance * ( 2.43 * InRadiance + 0.59 ) + 0.14;

    return Saturate( Numerator / Denominator );
}

#endif // LUMEN_COLOR_TONEMAP_GLSL

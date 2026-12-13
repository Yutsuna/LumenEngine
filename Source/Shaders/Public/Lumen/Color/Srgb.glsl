/**
 * @file Srgb.glsl
 * @brief Linear to sRGB transfer function.
 */

#ifndef LUMEN_COLOR_SRGB_GLSL
#define LUMEN_COLOR_SRGB_GLSL

/**
 * @brief Linear to sRGB transfer function.
 */
vec3 LinearToSrgb ( const vec3 InLinear )
{
    const vec3 Linear  = max( InLinear, vec3( 0.0 ) );
    const vec3 Low     = Linear * 12.92;
    const vec3 High    = 1.055 * pow( Linear, vec3( 1.0 / 2.4 ) ) - 0.055;
    const bvec3 UseLow = lessThanEqual( Linear, vec3( 0.0031308 ) );

    return mix( High, Low, UseLow );
}

#endif // LUMEN_COLOR_SRGB_GLSL

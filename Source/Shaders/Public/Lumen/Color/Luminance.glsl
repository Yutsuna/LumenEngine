/**
 * @file Luminance.glsl
 * @brief Relative luminance of linear Rec.709 radiance.
 */

#ifndef LUMEN_COLOR_LUMINANCE_GLSL
#define LUMEN_COLOR_LUMINANCE_GLSL

/** Rec.709 / sRGB luminance weights. The renderer mirrors them where it ranks emitters by power. */
const vec3 LuminanceWeights = vec3( 0.2126, 0.7152, 0.0722 );

/**
 * @brief Relative luminance of a linear colour.
 */
float Luminance ( const vec3 InColor )
{
    return dot( InColor, LuminanceWeights );
}

#endif // LUMEN_COLOR_LUMINANCE_GLSL

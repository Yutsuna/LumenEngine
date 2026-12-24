/**
 * @file Display.glsl
 * @brief From linear scene radiance to the displayed colour, the same for every technique: exposure, ACES tone
 *        mapping, sRGB and dither.
 */

#ifndef LUMEN_COLOR_DISPLAY_GLSL
#define LUMEN_COLOR_DISPLAY_GLSL

#include <Lumen/Color/Srgb.glsl>
#include <Lumen/Color/Tonemap.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Random/Pcg.glsl>

/**
 * @brief Displayable colour of a pixel, in [0, 1].
 * @param InRadiance Linear scene radiance; a value that is not finite shows black.
 * @param InExposure Linear exposure applied before tone mapping.
 * @param InPixel Pixel of the target, which the dither varies with.
 */
vec3 EncodeDisplay ( const vec3 InRadiance, const float InExposure, const uvec2 InPixel )
{
    /**
     * INFO: A triangular dither of one 8-bit step hides the banding of smooth gradients (sky, soft shadows).
     */
    const uvec3 Hash   = PcgHash3( uvec3( InPixel, 0u ) );
    const vec2 Random  = vec2( Hash.xy >> 8u ) * ( 1.0 / 16777216.0 );
    const float Dither = ( Random.x + Random.y - 1.0 ) / 255.0;

    const vec3 Radiance = IsFinite( InRadiance ) ? InRadiance : vec3( 0.0 );
    const vec3 Display  = LinearToSrgb( TonemapAces( Radiance * InExposure ) );
    return Saturate( Display + vec3( Dither ) );
}

#endif // LUMEN_COLOR_DISPLAY_GLSL

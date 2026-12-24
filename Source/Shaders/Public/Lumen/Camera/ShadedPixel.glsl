/**
 * @file ShadedPixel.glsl
 * @brief From a pixel of the target to the pixel of the shaded image it shows. Reads Frame.Resolve.
 */

#ifndef LUMEN_CAMERA_SHADED_PIXEL_GLSL
#define LUMEN_CAMERA_SHADED_PIXEL_GLSL

/**
 * @brief Pixel of the shaded image under a target position: the image may be shaded at a lower resolution than the
 *        target, and is then upscaled to the nearest neighbour.
 * @param InFragCoord Position on the target, gl_FragCoord.xy.
 */
ivec2 ShadedPixel ( const vec2 InFragCoord )
{
    const ivec2 LastPixel = ivec2( Frame.Resolve.InternalExtent ) - 1;
    return clamp( ivec2( InFragCoord * Frame.Resolve.RenderScale ), ivec2( 0 ), LastPixel );
}

#endif // LUMEN_CAMERA_SHADED_PIXEL_GLSL

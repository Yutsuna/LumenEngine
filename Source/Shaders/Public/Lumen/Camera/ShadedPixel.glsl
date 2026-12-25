/**
 * @file ShadedPixel.glsl
 * @brief Pixels of the shaded image, and the one a pixel of the target shows. Reads Frame.Resolve.
 */

#ifndef LUMEN_CAMERA_SHADED_PIXEL_GLSL
#define LUMEN_CAMERA_SHADED_PIXEL_GLSL

/**
 * @brief Pixel of the shaded image furthest from its origin.
 */
ivec2 LastShadedPixel ()
{
    return ivec2( Frame.Resolve.InternalExtent ) - 1;
}

/* */

/**
 * @brief Pixel of the shaded image under a target position: the image may be shaded at a lower resolution than the
 *        target, and is then upscaled to the nearest neighbour.
 * @param InFragCoord Position on the target, gl_FragCoord.xy.
 */
ivec2 ShadedPixel ( const vec2 InFragCoord )
{
    return clamp( ivec2( InFragCoord * Frame.Resolve.RenderScale ), ivec2( 0 ), LastShadedPixel() );
}

#endif // LUMEN_CAMERA_SHADED_PIXEL_GLSL

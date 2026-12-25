/**
 * @file Velocity.glsl
 * @brief Motion of a point across the screen between the previous image and the current one.
 */

#ifndef LUMEN_RASTER_VELOCITY_GLSL
#define LUMEN_RASTER_VELOCITY_GLSL

/** Offset longer than the image in texture coordinates: the history it points at is never read. */
const vec2 OffScreenVelocity = vec2( 2.0 );

/**
 * @brief Offset, in texture coordinates, from where a point is in the current image to where it was in the previous one.
 *        A point that was behind the camera has no previous position: the offset then leaves the image.
 */
vec2 ScreenVelocity ( const vec4 InClipPosition, const vec4 InPreviousClipPosition )
{
    if ( InClipPosition.w <= 0.0 || InPreviousClipPosition.w <= 0.0 )
    {
        return OffScreenVelocity;
    }
    return ( InPreviousClipPosition.xy / InPreviousClipPosition.w - InClipPosition.xy / InClipPosition.w ) * 0.5;
}

#endif // LUMEN_RASTER_VELOCITY_GLSL

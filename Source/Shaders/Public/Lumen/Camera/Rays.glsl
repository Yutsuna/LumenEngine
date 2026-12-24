/**
 * @file Rays.glsl
 * @brief Directions of the pinhole camera through the pixels of the shaded image. Reads Frame.Camera and Frame.Resolve.
 */

#ifndef LUMEN_CAMERA_RAYS_GLSL
#define LUMEN_CAMERA_RAYS_GLSL

/**
 * @brief Direction through a continuous pixel position whose component along the camera axis is one.
 * @param InPixelPosition Position in pixels, origin at the lower-left corner, (0.5, 0.5) being the centre of the
 *        first pixel.
 */
vec3 CameraDepthDirection ( const vec2 InPixelPosition, const vec3 InForward, const vec3 InRight )
{
    const vec3 Up         = cross( InRight, InForward );
    const vec2 Ndc        = ( InPixelPosition / Frame.Resolve.InternalExtent ) * 2.0 - 1.0;
    const vec3 Horizontal = InRight * ( Ndc.x * Frame.Camera.AspectRatio );
    const vec3 Vertical   = Up * Ndc.y;
    return InForward + ( Horizontal + Vertical ) * Frame.Camera.TanHalfFovY;
}

#endif // LUMEN_CAMERA_RAYS_GLSL

/**
 * @file Footprint.glsl
 * @brief Size of a pixel seen from the camera. Reads Frame.Camera and Frame.Resolve.
 */

#ifndef LUMEN_CAMERA_FOOTPRINT_GLSL
#define LUMEN_CAMERA_FOOTPRINT_GLSL

/**
 * @brief Width of a pixel, in world units, on a plane one unit away from the camera and facing it.
 */
float PixelFootprint ()
{
    return 2.0 * Frame.Camera.TanHalfFovY / Frame.Resolve.InternalExtent.y;
}

#endif // LUMEN_CAMERA_FOOTPRINT_GLSL

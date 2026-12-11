/**
 * @file Camera.glsl
 * @brief Primary ray generation for the pinhole camera.
 */

#ifndef LUMEN_PT_INTEGRATOR_CAMERA_GLSL
#define LUMEN_PT_INTEGRATOR_CAMERA_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Geometry/Ray.glsl>

#include <Lumen/PathTracing/Layout/FrameParams.glsl>

/**
 * @brief Ray through a continuous position of the accumulation target.
 * @param InPixelPosition Position in pixels, origin at the lower-left corner, (0.5, 0.5) being the centre of the first pixel.
 *        Adding a sub-pixel jitter to it is what antialiases the accumulated image.
 */
FRay GeneratePrimaryRay ( const vec2 InPixelPosition )
{
    const vec2 Ndc          = ( InPixelPosition / Frame.Resolve.InternalExtent ) * 2.0 - 1.0;
    const vec3 Horizontal   = Frame.Camera.Right * ( Ndc.x * Frame.Camera.AspectRatio );
    const vec3 Vertical     = Frame.Camera.Up * Ndc.y;
    const vec3 CameraOffset = ( Horizontal + Vertical ) * Frame.Camera.TanHalfFovY;
    const vec3 Direction    = normalize( Frame.Camera.Forward + CameraOffset );

    return MakeRay( Frame.Camera.Position, Direction, Frame.Integrator.RayEpsilon, LUMEN_FAR_DISTANCE );
}

#endif // LUMEN_PT_INTEGRATOR_CAMERA_GLSL

/**
 * @file Camera.glsl
 * @brief Primary ray generation for the pinhole camera, and projection into the camera of the previous frame.
 */

#ifndef LUMEN_PT_INTEGRATOR_CAMERA_GLSL
#define LUMEN_PT_INTEGRATOR_CAMERA_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Geometry/Ray.glsl>

/** Smallest depth along the previous camera's axis a point may have to be projected into it. */
const float CameraMinProjectionDepth = 1.0e-4;

/**
 * @brief Unit direction through a continuous pixel position of a camera with the given basis.
 * @param InPixelPosition Position in pixels, origin at the lower-left corner, (0.5, 0.5) being the centre of the
 *        first pixel.
 */
vec3 CameraDirectionThrough ( const vec2 InPixelPosition, const vec3 InForward, const vec3 InRight )
{
    const vec3 Up           = cross( InRight, InForward );
    const vec2 Ndc          = ( InPixelPosition / Frame.Resolve.InternalExtent ) * 2.0 - 1.0;
    const vec3 Horizontal   = InRight * ( Ndc.x * Frame.Camera.AspectRatio );
    const vec3 Vertical     = Up * Ndc.y;
    const vec3 CameraOffset = ( Horizontal + Vertical ) * Frame.Camera.TanHalfFovY;
    return normalize( InForward + CameraOffset );
}

/* */

/**
 * @brief Ray through a continuous position of the accumulation target.
 * @param InPixelPosition Position in pixels (see CameraDirectionThrough). Adding a sub-pixel jitter to it is
 *        what antialiases the accumulated image.
 */
FRay GeneratePrimaryRay ( const vec2 InPixelPosition )
{
    const vec3 Direction = CameraDirectionThrough( InPixelPosition, Frame.Camera.Forward, Frame.Camera.Right );
    return MakeRay( Frame.Camera.Position, Direction, Frame.Integrator.RayEpsilon, LUMEN_FAR_DISTANCE );
}

/* */

/**
 * @brief World position the previous frame stored for a pixel: its camera ray at the stored distance.
 */
vec3 PreviousCameraPoint ( const vec2 InPixelPosition, const float InDistance )
{
    const vec3 Direction = CameraDirectionThrough( InPixelPosition, Frame.History.PreviousForward, Frame.History.PreviousRight );
    return Frame.History.PreviousPosition + Direction * InDistance;
}

/* */

/**
 * @brief Continuous pixel position at which the previous camera saw a world direction from its position,
 *        or a point at infinity when InbAtInfinity is set (InPoint is then a direction).
 * @return Whether the point lies in front of the previous camera.
 */
bool ProjectToPreviousCamera ( const vec3 InPoint, const bool InbAtInfinity, out vec2 OutPixelPosition )
{
    OutPixelPosition = vec2( -1.0 );

    const vec3 Offset = InbAtInfinity ? InPoint : InPoint - Frame.History.PreviousPosition;
    const vec3 Up     = cross( Frame.History.PreviousRight, Frame.History.PreviousForward );
    const float Depth = dot( Offset, Frame.History.PreviousForward );
    if ( Depth <= CameraMinProjectionDepth )
    {
        return false;
    }

    const float Scale = 1.0 / ( Depth * Frame.Camera.TanHalfFovY );
    const vec2 Ndc =
        vec2( dot( Offset, Frame.History.PreviousRight ) * Scale / Frame.Camera.AspectRatio, dot( Offset, Up ) * Scale );
    OutPixelPosition = ( Ndc * 0.5 + 0.5 ) * Frame.Resolve.InternalExtent;
    return true;
}

#endif // LUMEN_PT_INTEGRATOR_CAMERA_GLSL

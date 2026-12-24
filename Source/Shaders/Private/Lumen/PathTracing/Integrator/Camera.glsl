/**
 * @file Camera.glsl
 * @brief Primary ray generation for the pinhole camera, and projection into the cameras of the past.
 */

#ifndef LUMEN_PT_INTEGRATOR_CAMERA_GLSL
#define LUMEN_PT_INTEGRATOR_CAMERA_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Geometry/Ray.glsl>
#include <Lumen/Random/Pcg.glsl>

/** Smallest depth along a camera's axis a point may have to be projected into it. */
const float CameraMinProjectionDepth = 1.0e-4;

/**
 * @struct FPixelDirections
 * @brief Directions through the centres of the pixels around one of them, scaled so that a depth along the camera
 *        axis times a direction is an offset from the camera. They are linear in the pixel position.
 */
struct FPixelDirections
{
    vec3 Center; /**< Through the centre of the pixel. */
    vec3 StepX;  /**< Change from a pixel to the next one on its right. */
    vec3 StepY;  /**< Change from a pixel to the next one above. */
};

/* */

/**
 * @brief Whether one ray stands for the whole of its pixel, as opposed to a still view, which averages thousands.
 * @details That is a moving view: it reuses a history that another camera or another light left.
 */
bool ShowsSingleRays ()
{
    return ( Frame.Slots.Flags & LUMEN_PT_SLOTS_SETTLED ) == 0u && Frame.History.HistoryCount != 0u;
}

/* */

/** Steps of the offset of a moving view from one image to the next: they cover the pixel evenly (plastic number). */
const uvec2 MovingOffsetStep = uvec2( 3242174889u, 2447445414u );

/**
 * @brief Where the camera ray of a pixel crosses it, in [0, 1) along each axis.
 * @details A still view averages thousands of rays, drawn at random for each pixel. A moving view shows one: drawn for each
 *          pixel, the outline of an object would be a dotted line. All its pixels share one offset, which changes with the
 *          image: outlines stay sharp, and the next images smooth them.
 */
vec2 PrimaryRayOffset ( inout FRng InOutRng )
{
    const vec2 Random = RngNextFloat2( InOutRng );
    if ( !ShowsSingleRays() )
    {
        return Random;
    }
    return vec2( ( Frame.Integrator.SampleIndex * MovingOffsetStep ) >> 8u ) * ( 1.0 / 16777216.0 );
}

/* */

/**
 * @brief Width of a pixel, in world units, on a plane one unit away from the camera and facing it.
 */
float PixelFootprint ()
{
    return 2.0 * Frame.Camera.TanHalfFovY / Frame.Resolve.InternalExtent.y;
}

/* */

/**
 * @brief Width of what a camera ray stands for, at a distance of one: a pixel, or nothing when many rays share it.
 */
float PrimaryConeAngle ()
{
    return ShowsSingleRays() ? PixelFootprint() : 0.0;
}

/* */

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

/* */

/**
 * @brief Directions through a pixel and its neighbours for a camera with the given basis.
 */
FPixelDirections MakePixelDirections ( const ivec2 InPixel, const vec3 InForward, const vec3 InRight )
{
    const float WidthScale = 2.0 * Frame.Camera.TanHalfFovY * Frame.Camera.AspectRatio / Frame.Resolve.InternalExtent.x;

    FPixelDirections Directions;
    Directions.Center = CameraDepthDirection( vec2( InPixel ) + 0.5, InForward, InRight );
    Directions.StepX  = InRight * WidthScale;
    Directions.StepY  = cross( InRight, InForward ) * PixelFootprint();
    return Directions;
}

/* */

/**
 * @brief Direction through the pixel InOffset pixels away from the one the directions were made for.
 */
vec3 NeighbourDirection ( const FPixelDirections InDirections, const vec2 InOffset )
{
    return InDirections.Center + InDirections.StepX * InOffset.x + InDirections.StepY * InOffset.y;
}

/* */

/**
 * @brief Ray through a continuous position of the image.
 * @param InPixelPosition Position in pixels (see CameraDepthDirection). Adding a sub-pixel jitter to it is what
 *        antialiases the accumulated image.
 */
FRay GeneratePrimaryRay ( const vec2 InPixelPosition )
{
    const vec3 Direction = normalize( CameraDepthDirection( InPixelPosition, Frame.Camera.Forward, Frame.Camera.Right ) );
    return MakeRay( Frame.Camera.Position, Direction, Frame.Integrator.RayEpsilon, LUMEN_FAR_DISTANCE );
}

/* */

/**
 * @brief Continuous pixel position at which a camera of the past saw a point.
 * @param InOffset World-space offset of the point from that camera, or a direction for a point at infinity.
 * @return Whether the point lies in front of that camera.
 */
bool ProjectOffsetToCamera ( const vec3 InOffset, const vec3 InForward, const vec3 InRight, out vec2 OutPixelPosition )
{
    OutPixelPosition  = vec2( -1.0 );
    const float Depth = dot( InOffset, InForward );
    if ( Depth <= CameraMinProjectionDepth )
    {
        return false;
    }

    const vec3 Up     = cross( InRight, InForward );
    const float Scale = 1.0 / ( Depth * Frame.Camera.TanHalfFovY );
    const vec2 Ndc    = vec2( dot( InOffset, InRight ) * Scale / Frame.Camera.AspectRatio, dot( InOffset, Up ) * Scale );
    OutPixelPosition  = ( Ndc * 0.5 + 0.5 ) * Frame.Resolve.InternalExtent;
    return true;
}

#endif // LUMEN_PT_INTEGRATOR_CAMERA_GLSL

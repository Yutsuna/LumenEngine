/**
 * @file Sky.frag
 * @brief Sky behind the surfaces: drawn on the far plane, where the depth test keeps the pixels no surface covered.
 */

#version 460 core

#pragma lumen_program Sky

#include <Lumen/Raster/Layout/FrameParams.glsl>

#include <Lumen/Camera/Rays.glsl>

layout( binding = 0 ) uniform sampler2D CloudNoise;

#include <Lumen/Lighting/Sky.glsl>

#include <Lumen/Raster/AntiAliasing/Velocity.glsl>

layout( location = 0 ) out vec4 OutColor;
layout( location = 1 ) out vec2 OutVelocity; /**< Kept with TAA only: where this direction was in the previous image. */

void main ()
{
    /**
     * INFO: The rays come from the camera basis, the surfaces from the matrix: the shift TAA gives the matrix is where
     *       it sends the view axis, and the rays follow it. Without a perspective camera the axis has no image.
     */
    const vec4 Axis  = Frame.ViewProjection * vec4( Frame.Camera.Forward, 0.0 );
    const vec2 Shift = Axis.w != 0.0 ? ( Axis.xy / Axis.w ) * 0.5 * Frame.Resolve.InternalExtent : vec2( 0.0 );

    const vec3 Direction = normalize( CameraDepthDirection( gl_FragCoord.xy - Shift, Frame.Camera.Forward, Frame.Camera.Right ) );
    const vec3 Radiance  = SkyRadiance( Frame.Camera.Position, Direction, PixelFootprint(), 1.0 );

    OutColor = vec4( min( Radiance, vec3( RasterMaxRadiance ) ), 1.0 );
    OutVelocity =
        ScreenVelocity( Frame.ViewProjection * vec4( Direction, 0.0 ), Frame.PreviousClipFromObject * vec4( Direction, 0.0 ) );
}

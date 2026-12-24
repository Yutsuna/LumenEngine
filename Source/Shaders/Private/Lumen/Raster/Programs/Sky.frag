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

layout( location = 0 ) out vec4 OutColor;

void main ()
{
    const vec3 Direction = normalize( CameraDepthDirection( gl_FragCoord.xy, Frame.Camera.Forward, Frame.Camera.Right ) );
    const vec3 Radiance  = SkyRadiance( Frame.Camera.Position, Direction, PixelFootprint(), 1.0 );

    OutColor = vec4( min( Radiance, vec3( RasterMaxRadiance ) ), 1.0 );
}

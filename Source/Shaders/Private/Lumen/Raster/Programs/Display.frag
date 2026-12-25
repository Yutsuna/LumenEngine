/**
 * @file Display.frag
 * @brief Displayable image of the linear radiance of a raster scene: upscale, exposure, tone mapping and sRGB. The scene
 *        depth is upscaled with it, so that what is drawn over the image is still hidden by the scene.
 */

#version 460 core

#pragma lumen_program Display

#include <Lumen/Color/Display.glsl>
#include <Lumen/Raster/Layout/FrameParams.glsl>

#include <Lumen/Camera/ShadedPixel.glsl>

layout( binding = 0 ) uniform sampler2D Scene;
layout( binding = 1 ) uniform sampler2D SceneDepth;

layout( location = 0 ) out vec4 OutColor;

void main ()
{
    const ivec2 Pixel   = ShadedPixel( gl_FragCoord.xy );
    const vec3 Radiance = texelFetch( Scene, Pixel, 0 ).rgb;

    OutColor     = vec4( EncodeDisplay( Radiance, Frame.Resolve.Exposure, uvec2( gl_FragCoord.xy ) ), 1.0 );
    gl_FragDepth = texelFetch( SceneDepth, Pixel, 0 ).r;
}

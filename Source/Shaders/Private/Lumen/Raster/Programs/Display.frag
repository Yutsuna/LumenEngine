/**
 * @file Display.frag
 * @brief Displayable image of the linear radiance of a raster scene: upscale, exposure, tone mapping and sRGB.
 */

#version 460 core

#pragma lumen_program Display

#include <Lumen/Color/Display.glsl>
#include <Lumen/Lighting/FrameBlocks.glsl>

layout( std140, binding = 0 ) uniform LumenRasterFrame
{
    FResolveParams Resolve;
}
Frame;

#include <Lumen/Camera/ShadedPixel.glsl>

layout( binding = 0 ) uniform sampler2D Scene;

layout( location = 0 ) out vec4 OutColor;

void main ()
{
    const vec3 Radiance = texelFetch( Scene, ShadedPixel( gl_FragCoord.xy ), 0 ).rgb;

    OutColor = vec4( EncodeDisplay( Radiance, Frame.Resolve.Exposure, uvec2( gl_FragCoord.xy ) ), 1.0 );
}

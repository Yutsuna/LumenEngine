/**
 * @file ResolveSamples.frag
 * @brief One pixel of the scene from its samples (MSAA). A plain mean of the radiance would leave stairs along very
 *        bright edges, so each sample is weighed by 1 / (1 + luminance). The nearest sample gives the depth.
 */

#version 460 core

#pragma lumen_program ResolveSamples

#include <Lumen/Raster/Layout/FrameParams.glsl>

#include <Lumen/Raster/AntiAliasing/RadianceWeight.glsl>

layout( binding = 0 ) uniform sampler2DMS Scene;
layout( binding = 1 ) uniform sampler2DMS SceneDepth;

layout( location = 0 ) out vec4 OutColor;

void main ()
{
    const ivec2 Pixel     = ivec2( gl_FragCoord.xy );
    const int SampleCount = textureSamples( Scene );

    vec3 Sum      = vec3( 0.0 );
    float Nearest = 0.0; /**< The depth is reversed: the nearest sample holds the largest one. */
    for ( int Sample = 0; Sample < SampleCount; ++Sample )
    {
        Sum += CompressRadiance( texelFetch( Scene, Pixel, Sample ).rgb );
        Nearest = max( Nearest, texelFetch( SceneDepth, Pixel, Sample ).r );
    }

    OutColor     = vec4( ExpandRadiance( Sum / float( SampleCount ) ), 1.0 );
    gl_FragDepth = Nearest;
}

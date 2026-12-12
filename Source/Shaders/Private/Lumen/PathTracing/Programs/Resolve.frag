/**
 * @file Resolve.frag
 * @brief Turns the linear accumulation into a displayable image: exposure, tone mapping, sRGB.
 */

#version 460 core

#include <Lumen/Color/Srgb.glsl>
#include <Lumen/Color/Tonemap.glsl>
#include <Lumen/Core/Math.glsl>

#include <Lumen/PathTracing/Layout/FrameParams.glsl>

layout( binding = LUMEN_PT_BINDING_ACCUMULATION_TEXTURE ) uniform sampler2D Accumulation;

layout( location = 0 ) out vec4 OutColor;

void main ()
{
    /**
     * INFO: The accumulation may be rendered at a lower resolution than the target:
     *       nearest-neighbour upscale.
     */
    const ivec2 LastTexel = ivec2( Frame.Resolve.InternalExtent ) - ivec2( 1 );
    const ivec2 Texel     = clamp( ivec2( gl_FragCoord.xy * Frame.Resolve.RenderScale ), ivec2( 0 ), LastTexel );

    vec3 Radiance = texelFetch( Accumulation, Texel, 0 ).rgb;
    if ( !IsFinite( Radiance ) )
    {
        Radiance = vec3( 0.0 );
    }

    OutColor = vec4( LinearToSrgb( TonemapAces( Radiance * Frame.Resolve.Exposure ) ), 1.0 );
}

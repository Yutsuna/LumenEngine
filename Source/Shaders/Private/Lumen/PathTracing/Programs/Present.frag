/**
 * @file Present.frag
 * @brief Displayable image: lighting times albedo, exposure, tone mapping and sRGB.
 */

#version 460 core

#include <Lumen/Color/Srgb.glsl>
#include <Lumen/Color/Tonemap.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Random/Pcg.glsl>

#include <Lumen/PathTracing/Layout/FrameParams.glsl>

#include <Lumen/PathTracing/Storage/ShownLighting.glsl>
#include <Lumen/PathTracing/Storage/SlotLayout.glsl>
#include <Lumen/PathTracing/Storage/SurfaceGuide.glsl>

layout( binding = LUMEN_PT_BINDING_LIGHTING_TEXTURE ) uniform sampler2D Lighting;
layout( binding = LUMEN_PT_BINDING_ALBEDO_TEXTURE ) uniform sampler2D Albedo;

layout( binding = LUMEN_PT_BINDING_GUIDE_TEXTURE ) uniform usampler2D Guide;

layout( location = 0 ) out vec4 OutColor;

/** Largest relative gap between the depths of two neighbouring pixels of the same surface. */
const float NeighbourDepthTolerance = 0.05;
/** Largest gap between the stored components of two neighbouring normals of the same surface. */
const int NeighbourNormalTolerance = 8;

/**
 * @brief Whether two neighbouring pixels show the same surface.
 */
bool IsSameSurface ( const uint InLeft, const uint InRight )
{
    const ivec2 Left       = ivec2( InLeft & 0xFFu, ( InLeft >> 8u ) & 0xFFu );
    const ivec2 Right      = ivec2( InRight & 0xFFu, ( InRight >> 8u ) & 0xFFu );
    const float LeftDepth  = SurfaceGuideDepth( InLeft );
    const float RightDepth = SurfaceGuideDepth( InRight );
    return ( ( InLeft ^ InRight ) & SurfaceGuideOtherFace ) == 0u &&
           all( lessThanEqual( abs( Left - Right ), ivec2( NeighbourNormalTolerance ) ) ) &&
           abs( LeftDepth - RightDepth ) <= NeighbourDepthTolerance * LeftDepth;
}

/* */

/**
 * @brief Lighting of a pixel of a moving view, blended with that of the pixels around it.
 */
vec3 BlendSlots ( const ivec2 InPixel, const ivec2 InLastPixel, const vec3 InLighting )
{
    const uint Center = texelFetch( Guide, PixelToTexel( InPixel ), 0 ).x;
    if ( Center == SurfaceGuideSky )
    {
        return InLighting;
    }

    vec3 Sum          = InLighting * 0.25;
    float TotalWeight = 0.25;
    for ( int Tap = 0; Tap < 9; Tap++ )
    {
        const ivec2 Offset = ivec2( Tap % 3, Tap / 3 ) - 1;
        const ivec2 Pixel  = clamp( InPixel + Offset, ivec2( 0 ), InLastPixel );
        const ivec2 Texel  = PixelToTexel( Pixel );
        if ( Tap == 4 || !IsSameSurface( Center, texelFetch( Guide, Texel, 0 ).x ) )
        {
            continue;
        }
        const float Weight = ( Offset.x == 0 ? 0.5 : 0.25 ) * ( Offset.y == 0 ? 0.5 : 0.25 );
        Sum += max( texelFetch( Lighting, Texel, 0 ).rgb, vec3( 0.0 ) ) * Weight;
        TotalWeight += Weight;
    }
    return Sum / TotalWeight;
}

/* */

void main ()
{
    /**
     * INFO: The image may be traced at a lower resolution than the target: nearest-neighbour upscale.
     */
    const ivec2 LastPixel = ivec2( Frame.Resolve.InternalExtent ) - 1;
    const ivec2 Pixel     = clamp( ivec2( gl_FragCoord.xy * Frame.Resolve.RenderScale ), ivec2( 0 ), LastPixel );
    const ivec2 Texel     = PixelToTexel( Pixel );

    const vec4 AlbedoTexel = texelFetch( Albedo, Texel, 0 );
    vec3 Shown             = max( texelFetch( Lighting, Texel, 0 ).rgb, vec3( 0.0 ) );
    if ( ( Frame.Slots.Flags & LUMEN_PT_SLOTS_SMOOTH ) != 0u &&
         ( UnpackAlbedoFlags( AlbedoTexel ) & PrimaryFlagSharpLights ) == 0u )
    {
        Shown = BlendSlots( Pixel, LastPixel, Shown );
    }

    vec3 Radiance = Shown * UnpackAlbedo( AlbedoTexel );
    if ( !IsFinite( Radiance ) )
    {
        Radiance = vec3( 0.0 );
    }

    /**
     * INFO: A triangular dither of one 8-bit step hides the banding of smooth gradients (sky, soft shadows).
     */
    const uvec3 Hash   = PcgHash3( uvec3( uvec2( gl_FragCoord.xy ), 0u ) );
    const vec2 Random  = vec2( Hash.xy >> 8u ) * ( 1.0 / 16777216.0 );
    const float Dither = ( Random.x + Random.y - 1.0 ) / 255.0;

    const vec3 Display = LinearToSrgb( TonemapAces( Radiance * Frame.Resolve.Exposure ) );
    OutColor           = vec4( Saturate( Display + vec3( Dither ) ), 1.0 );
}

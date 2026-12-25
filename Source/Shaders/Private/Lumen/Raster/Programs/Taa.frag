/**
 * @file Taa.frag
 * @brief Temporal anti-aliasing: the scene, shifted by a fraction of a pixel every image, blended with the history of
 *        the images before it, found back by the velocity. A past colour is kept only within the spread of the colours
 *        around the pixel today, which is what removes the trail of what moved or appeared.
 */

#version 460 core

#pragma lumen_program Taa

#include <Lumen/Raster/Layout/FrameParams.glsl>

#include <Lumen/Raster/AntiAliasing/RadianceWeight.glsl>

layout( binding = 0 ) uniform sampler2D Scene;
layout( binding = 1 ) uniform sampler2D History;
layout( binding = 2 ) uniform sampler2D Velocity;
layout( binding = 3 ) uniform sampler2D SceneDepth;

layout( location = 0 ) out vec4 OutColor;

/** Pixels on each side of the current one that give the spread of the colours around it. */
const int NeighbourRadius = 1;

/** Smallest half side of the box of past colours, so that a flat neighbourhood divides by something. */
const float SmallestBoxExtent = 1e-5;

/* */

/**
 * @brief History at InUv, filtered by a Catmull-Rom kernel (five bilinear reads): a bilinear read alone would blur the
 *        image a little more every time it is resampled.
 */
vec3 SampleHistory ( const vec2 InUv )
{
    const vec2 Extent   = Frame.Resolve.InternalExtent;
    const vec2 Position = InUv * Extent;
    const vec2 Center   = floor( Position - 0.5 ) + 0.5;
    const vec2 Fraction = Position - Center;

    /**
     * INFO: Catmull-Rom weights of the four texels; the two middle ones are read at once, between them.
     */
    const vec2 WeightBefore = Fraction * ( -0.5 + Fraction * ( 1.0 - 0.5 * Fraction ) );
    const vec2 WeightFirst  = 1.0 + Fraction * Fraction * ( -2.5 + 1.5 * Fraction );
    const vec2 WeightSecond = Fraction * ( 0.5 + Fraction * ( 2.0 - 1.5 * Fraction ) );
    const vec2 WeightAfter  = Fraction * Fraction * ( -0.5 + 0.5 * Fraction );
    const vec2 WeightMiddle = WeightFirst + WeightSecond;

    const vec2 UvBefore = ( Center - 1.0 ) / Extent;
    const vec2 UvAfter  = ( Center + 2.0 ) / Extent;
    const vec2 UvMiddle = ( Center + WeightSecond / WeightMiddle ) / Extent;

    const float WeightLeft   = WeightBefore.x * WeightMiddle.y;
    const float WeightRight  = WeightAfter.x * WeightMiddle.y;
    const float WeightBottom = WeightMiddle.x * WeightBefore.y;
    const float WeightTop    = WeightMiddle.x * WeightAfter.y;
    const float WeightCenter = WeightMiddle.x * WeightMiddle.y;

    const vec3 Sum = textureLod( History, vec2( UvBefore.x, UvMiddle.y ), 0.0 ).rgb * WeightLeft +
                     textureLod( History, vec2( UvAfter.x, UvMiddle.y ), 0.0 ).rgb * WeightRight +
                     textureLod( History, vec2( UvMiddle.x, UvBefore.y ), 0.0 ).rgb * WeightBottom +
                     textureLod( History, vec2( UvMiddle.x, UvAfter.y ), 0.0 ).rgb * WeightTop +
                     textureLod( History, UvMiddle, 0.0 ).rgb * WeightCenter;

    return max( Sum / ( WeightLeft + WeightRight + WeightBottom + WeightTop + WeightCenter ), vec3( 0.0 ) );
}

/* */

/** @brief InColor brought back to the box of InCenter and InExtent, along the line to its center. */
vec3 ClipToBox ( const vec3 InColor, const vec3 InCenter, const vec3 InExtent )
{
    const vec3 Offset   = InColor - InCenter;
    const vec3 Units    = abs( Offset ) / max( InExtent, vec3( SmallestBoxExtent ) );
    const float Largest = max( Units.x, max( Units.y, Units.z ) );
    return Largest > 1.0 ? InCenter + Offset / Largest : InColor;
}

/* */

void main ()
{
    const ivec2 Pixel     = ivec2( gl_FragCoord.xy );
    const ivec2 LastPixel = ivec2( Frame.Resolve.InternalExtent ) - 1;

    vec3 Current       = vec3( 0.0 );
    vec3 Sum           = vec3( 0.0 );
    vec3 SquareSum     = vec3( 0.0 );
    float NearestDepth = -1.0;
    ivec2 Nearest      = Pixel;
    float Neighbours   = 0.0;
    for ( int Row = -NeighbourRadius; Row <= NeighbourRadius; ++Row )
    {
        for ( int Column = -NeighbourRadius; Column <= NeighbourRadius; ++Column )
        {
            const ivec2 Neighbour = clamp( Pixel + ivec2( Column, Row ), ivec2( 0 ), LastPixel );
            const vec3 Color      = CompressRadiance( texelFetch( Scene, Neighbour, 0 ).rgb );
            const float Depth     = texelFetch( SceneDepth, Neighbour, 0 ).r;
            Sum += Color;
            SquareSum += Color * Color;
            Neighbours += 1.0;
            if ( Row == 0 && Column == 0 )
            {
                Current = Color;
            }
            if ( Depth > NearestDepth )
            {
                NearestDepth = Depth;
                Nearest      = Neighbour;
            }
        }
    }

    /**
     * INFO: The motion of the nearest surface around: an edge then moves with the object it outlines.
     */
    const vec2 Uv         = gl_FragCoord.xy / Frame.Resolve.InternalExtent;
    const vec2 PreviousUv = Uv + texelFetch( Velocity, Nearest, 0 ).xy;

    vec3 Color = Current;
    if ( Frame.AntiAliasing.TaaBlend < 1.0 && all( greaterThanEqual( PreviousUv, vec2( 0.0 ) ) ) &&
         all( lessThanEqual( PreviousUv, vec2( 1.0 ) ) ) )
    {
        const vec3 Mean      = Sum / Neighbours;
        const vec3 Deviation = sqrt( max( SquareSum / Neighbours - Mean * Mean, vec3( 0.0 ) ) );
        const vec3 Past =
            ClipToBox( CompressRadiance( SampleHistory( PreviousUv ) ), Mean, Deviation * Frame.AntiAliasing.TaaClampSigma );
        Color = mix( Past, Current, Frame.AntiAliasing.TaaBlend );
    }

    OutColor = vec4( min( ExpandRadiance( Color ), vec3( RasterMaxRadiance ) ), 1.0 );
}

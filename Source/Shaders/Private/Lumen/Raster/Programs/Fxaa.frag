/**
 * @file Fxaa.frag
 * @brief Fast approximate anti-aliasing of the displayed image, after tone mapping: where the contrast marks an edge,
 *        the walk along it finds its ends, and the pixel is read a fraction of a pixel across the edge accordingly.
 */

#version 460 core

#pragma lumen_program Fxaa

#include <Lumen/Color/Luminance.glsl>
#include <Lumen/Raster/Layout/FrameParams.glsl>

layout( binding = 0 ) uniform sampler2D Image;

layout( location = 0 ) out vec4 OutColor;

/** Contrast under which a pixel is left alone, however dark its neighbourhood. */
const float FxaaMinimumContrast = 1.0 / 32.0;

/** Distance, in pixels, of each step of the walk along an edge from the previous one. */
const float FxaaSteps[] = float[]( 1.0, 1.0, 1.0, 1.0, 1.5, 2.0, 2.0, 2.0, 4.0, 8.0 );

/** Share of the contrast across an edge the luminance along it must drift by for the walk to have reached an end. */
const float FxaaEndGradientShare = 0.25;

/** Weight, in the mean around a pixel, of a neighbour beside it and of one across a corner. */
const float FxaaSideWeight   = 2.0;
const float FxaaCornerWeight = 1.0;

/* */

/** @brief Luminance of the displayed colour at InUv. */
float SampleLuma ( const vec2 InUv )
{
    return Luminance( textureLod( Image, InUv, 0.0 ).rgb );
}

/* */

void main ()
{
    const vec2 Texel = 1.0 / vec2( textureSize( Image, 0 ) );
    const vec2 Uv    = gl_FragCoord.xy * Texel;

    const vec3 Center      = textureLod( Image, Uv, 0.0 ).rgb;
    const float LumaCenter = Luminance( Center );
    const float LumaNorth  = SampleLuma( Uv + vec2( 0.0, Texel.y ) );
    const float LumaSouth  = SampleLuma( Uv - vec2( 0.0, Texel.y ) );
    const float LumaEast   = SampleLuma( Uv + vec2( Texel.x, 0.0 ) );
    const float LumaWest   = SampleLuma( Uv - vec2( Texel.x, 0.0 ) );

    const float Highest  = max( LumaCenter, max( max( LumaNorth, LumaSouth ), max( LumaEast, LumaWest ) ) );
    const float Lowest   = min( LumaCenter, min( min( LumaNorth, LumaSouth ), min( LumaEast, LumaWest ) ) );
    const float Contrast = Highest - Lowest;
    if ( Contrast < max( FxaaMinimumContrast, Highest * Frame.AntiAliasing.FxaaEdgeThreshold ) )
    {
        OutColor = vec4( Center, 1.0 );
        return;
    }

    const float LumaNorthEast = SampleLuma( Uv + Texel );
    const float LumaSouthWest = SampleLuma( Uv - Texel );
    const float LumaNorthWest = SampleLuma( Uv + vec2( -Texel.x, Texel.y ) );
    const float LumaSouthEast = SampleLuma( Uv + vec2( Texel.x, -Texel.y ) );

    /**
     * INFO: Second differences over the three rows, then over the three columns.
     */
    const float Horizontal = abs( LumaNorthWest + LumaSouthWest - 2.0 * LumaWest ) +
                             2.0 * abs( LumaNorth + LumaSouth - 2.0 * LumaCenter ) +
                             abs( LumaNorthEast + LumaSouthEast - 2.0 * LumaEast );
    const float Vertical   = abs( LumaNorthWest + LumaNorthEast - 2.0 * LumaNorth ) +
                             2.0 * abs( LumaWest + LumaEast - 2.0 * LumaCenter ) +
                             abs( LumaSouthWest + LumaSouthEast - 2.0 * LumaSouth );
    const bool bHorizontal = Horizontal >= Vertical;

    /**
     * INFO: The edge lies on the side of the steepest neighbour, across its direction.
     */
    const float Positive         = bHorizontal ? LumaNorth : LumaEast;
    const float Negative         = bHorizontal ? LumaSouth : LumaWest;
    const float PositiveGradient = abs( Positive - LumaCenter );
    const float NegativeGradient = abs( Negative - LumaCenter );
    const bool bPositive         = PositiveGradient >= NegativeGradient;
    const float Across           = ( bHorizontal ? Texel.y : Texel.x ) * ( bPositive ? 1.0 : -1.0 );
    const float EdgeLuma         = 0.5 * ( LumaCenter + ( bPositive ? Positive : Negative ) );
    const float EndThreshold     = FxaaEndGradientShare * max( PositiveGradient, NegativeGradient );

    /**
     * INFO: Walk both ways between the two pixel rows, until the mean of the pair no longer matches the edge.
     */
    const vec2 Along  = bHorizontal ? vec2( Texel.x, 0.0 ) : vec2( 0.0, Texel.y );
    const vec2 Start  = Uv + ( bHorizontal ? vec2( 0.0, 0.5 * Across ) : vec2( 0.5 * Across, 0.0 ) );
    vec2 PositiveUv   = Start;
    vec2 NegativeUv   = Start;
    float PositiveEnd = 0.0;
    float NegativeEnd = 0.0;
    bool bPositiveEnd = false;
    bool bNegativeEnd = false;
    for ( int Step = 0; Step < FxaaSteps.length() && !( bPositiveEnd && bNegativeEnd ); ++Step )
    {
        if ( !bPositiveEnd )
        {
            PositiveUv += Along * FxaaSteps[Step];
            PositiveEnd  = SampleLuma( PositiveUv ) - EdgeLuma;
            bPositiveEnd = abs( PositiveEnd ) >= EndThreshold;
        }
        if ( !bNegativeEnd )
        {
            NegativeUv -= Along * FxaaSteps[Step];
            NegativeEnd  = SampleLuma( NegativeUv ) - EdgeLuma;
            bNegativeEnd = abs( NegativeEnd ) >= EndThreshold;
        }
    }

    const float PositiveDistance = bHorizontal ? PositiveUv.x - Uv.x : PositiveUv.y - Uv.y;
    const float NegativeDistance = bHorizontal ? Uv.x - NegativeUv.x : Uv.y - NegativeUv.y;
    const float Nearest          = min( PositiveDistance, NegativeDistance );
    const float NearestEnd       = PositiveDistance < NegativeDistance ? PositiveEnd : NegativeEnd;

    /**
     * INFO: Only the side of the step that leaves toward the other colour is blended.
     */
    const bool bLeaves     = ( NearestEnd < 0.0 ) != ( LumaCenter - EdgeLuma < 0.0 );
    const float EdgeOffset = bLeaves ? 0.5 - Nearest / ( PositiveDistance + NegativeDistance ) : 0.0;

    /**
     * INFO: A lone pixel or a thin line has no edge to walk: it is softened by how much it stands out.
     */
    const float Sides   = LumaNorth + LumaSouth + LumaEast + LumaWest;
    const float Corners = LumaNorthEast + LumaNorthWest + LumaSouthEast + LumaSouthWest;
    const float Mean = ( FxaaSideWeight * Sides + FxaaCornerWeight * Corners ) / ( 4.0 * ( FxaaSideWeight + FxaaCornerWeight ) );
    const float Standing   = smoothstep( 0.0, 1.0, clamp( abs( Mean - LumaCenter ) / Contrast, 0.0, 1.0 ) );
    const float LoneOffset = Standing * Standing * Frame.AntiAliasing.FxaaSubpixel;

    const float Offset = max( EdgeOffset, LoneOffset ) * Across;
    const vec2 FinalUv = Uv + ( bHorizontal ? vec2( 0.0, Offset ) : vec2( Offset, 0.0 ) );
    OutColor           = vec4( textureLod( Image, FinalUv, 0.0 ).rgb, 1.0 );
}

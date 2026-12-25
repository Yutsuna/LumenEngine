/**
 * @file SunShadow.glsl
 * @brief How much of the sun a point sees, from the cascaded shadow maps. Reads Frame.Camera, Frame.Sun, Frame.Shadow and
 *        a sampler2DArrayShadow named ShadowMap that the program declares, one layer per cascade.
 * @details The CPU places the cascades with the same mapping (Renderer/Raster/ShadowCascades.cpp).
 */

#ifndef LUMEN_RASTER_SUN_SHADOW_GLSL
#define LUMEN_RASTER_SUN_SHADOW_GLSL

/** Comparisons averaged for one point, spread over the filter disc. */
const int ShadowFilterTaps = 16;
/** Turn between two successive taps of the disc: the golden angle spreads them evenly. */
const float ShadowFilterTurn = 2.399963;
/** Texels of the cascade a point is moved off its surface, besides the filter radius, so it does not shadow itself. */
const float ShadowNormalOffset = 1.0;
/** Fraction of the shadow distance over which the shadows fade out. */
const float ShadowFadeFraction = 0.1;

/* */

/**
 * @brief Average of the comparisons over a disc of the filter radius; each one is itself a bilinear filter of four.
 */
float FilterShadow ( const vec2 InUv, const float InLayer, const float InDepth )
{
    const float Spread = Frame.Shadow.FilterRadius / float( textureSize( ShadowMap, 0 ).x );

    float Lit = 0.0;
    for ( int Tap = 0; Tap < ShadowFilterTaps; Tap++ )
    {
        const float Radius = sqrt( ( float( Tap ) + 0.5 ) / float( ShadowFilterTaps ) );
        const float Angle  = float( Tap ) * ShadowFilterTurn;
        const vec2 Offset  = vec2( cos( Angle ), sin( Angle ) ) * ( Radius * Spread );
        Lit += texture( ShadowMap, vec4( InUv + Offset, InLayer, InDepth ) );
    }
    return Lit / float( ShadowFilterTaps );
}

/* */

/**
 * @brief Fraction of the sun visible from a surface point, read in the first cascade that holds it: the finest one.
 * @param InPosition Point in world space.
 * @param InNormal Geometric normal of the surface there, on either side.
 */
float SunVisibility ( const vec3 InPosition, const vec3 InNormal )
{
    const float CameraDistance = distance( InPosition, Frame.Camera.Position );
    if ( CameraDistance >= Frame.Shadow.Distance )
    {
        return 1.0;
    }

    const vec3 TowardSun     = dot( InNormal, Frame.Sun.Direction ) < 0.0 ? -InNormal : InNormal;
    const float Resolution   = float( textureSize( ShadowMap, 0 ).x );
    const float MarginTexels = Frame.Shadow.FilterRadius + 1.0;
    const float Inside       = 1.0 - 2.0 * MarginTexels / Resolution;

    for ( int Cascade = 0; Cascade < Frame.Shadow.Cascades.length(); Cascade++ )
    {
        const vec4 Bounds    = Frame.Shadow.Cascades[Cascade];
        const float HalfSide = Bounds.w;
        if ( HalfSide <= 0.0 )
        {
            break;
        }

        const float Texel = 2.0 * HalfSide / Resolution;
        const vec3 Point  = InPosition + TowardSun * ( Texel * ( ShadowNormalOffset + Frame.Shadow.FilterRadius ) );
        const vec3 Light =
            vec3( dot( Frame.Shadow.LightRight, Point ), dot( Frame.Shadow.LightUp, Point ), dot( Frame.Sun.Direction, Point ) );
        const vec3 Local = ( Light - Bounds.xyz ) / HalfSide;
        if ( max( abs( Local.x ), abs( Local.y ) ) >= Inside || abs( Local.z ) >= 1.0 )
        {
            continue;
        }

        const float Lit = FilterShadow( Local.xy * 0.5 + 0.5, float( Cascade ), Local.z * 0.5 + 0.5 );
        const float Fade =
            smoothstep( Frame.Shadow.Distance * ( 1.0 - ShadowFadeFraction ), Frame.Shadow.Distance, CameraDistance );
        return mix( Lit, 1.0, Fade );
    }
    return 1.0;
}

#endif // LUMEN_RASTER_SUN_SHADOW_GLSL

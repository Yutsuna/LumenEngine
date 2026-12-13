/**
 * @file Ggx.glsl
 * @brief GGX microfacet reflection: distribution, height-correlated Smith masking, visible-normal sampling.
 * @details Every function works with cosines against the shading normal. The reflection lobe is
 *              f( V, L ) = F( V.H ) D( H ) G2( V, L ) / ( 4 ( N.V ) ( N.L ) )
 *          and it is sampled through the distribution of visible normals (Heitz 2018): the half vector is
 *          drawn among the microfacets the viewer actually sees, so no sample is wasted below the surface
 *          and the estimator f cos / pdf reduces to F G2 / G1( V ).
 */

#ifndef LUMEN_PT_MATERIAL_GGX_GLSL
#define LUMEN_PT_MATERIAL_GGX_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Random/Pcg.glsl>

/** Smallest roughness-squared handled: below it the lobe is a mirror for every practical purpose. */
const float GgxMinAlpha = 1.0e-3;

/** Cosines under this value make the lobe degenerate; such configurations evaluate to zero. */
const float GgxMinCosine = 1.0e-6;

/**
 * @brief Converts perceptual roughness to alpha, clamped to GgxMinAlpha.
 */
float GgxAlphaFromRoughness ( const float InRoughness )
{
    return max( Square( InRoughness ), GgxMinAlpha );
}

/* */

/**
 * @brief Normal distribution D( H ) for the cosine between the normal and the half vector.
 */
float GgxDistribution ( const float InCosNormalHalf, const float InAlpha )
{
    const float AlphaSquared = Square( InAlpha );
    const float Denominator  = Square( InCosNormalHalf ) * ( AlphaSquared - 1.0 ) + 1.0;
    return AlphaSquared / ( LUMEN_PI * max( Square( Denominator ), LUMEN_NEARLY_ZERO ) );
}

/* */

/**
 * @brief Smith auxiliary function Lambda for one direction.
 */
float GgxLambda ( const float InCosine, const float InAlpha )
{
    const float CosSquared = max( Square( InCosine ), LUMEN_NEARLY_ZERO );
    const float TanSquared = max( 1.0 - CosSquared, 0.0 ) / CosSquared;
    return 0.5 * ( sqrt( 1.0 + Square( InAlpha ) * TanSquared ) - 1.0 );
}

/* */

/**
 * @brief Smith masking term for one direction.
 */
float GgxSmithG1 ( const float InCosine, const float InAlpha )
{
    return 1.0 / ( 1.0 + GgxLambda( InCosine, InAlpha ) );
}

/* */

/**
 * @brief Height-correlated Smith masking-shadowing term.
 */
float GgxSmithG2 ( const float InCosView, const float InCosLight, const float InAlpha )
{
    return 1.0 / ( 1.0 + GgxLambda( InCosView, InAlpha ) + GgxLambda( InCosLight, InAlpha ) );
}

/* */

/**
 * @brief Reflection lobe without its Fresnel factor, multiplied by the cosine of the light: D G2 / ( 4 N.V ).
 */
float GgxReflectionCosine ( const float InCosView, const float InCosLight, const float InCosNormalHalf, const float InAlpha )
{
    if ( InCosView <= GgxMinCosine || InCosLight <= GgxMinCosine || InCosNormalHalf <= GgxMinCosine )
    {
        return 0.0;
    }
    return GgxDistribution( InCosNormalHalf, InAlpha ) * GgxSmithG2( InCosView, InCosLight, InAlpha ) / ( 4.0 * InCosView );
}

/* */

/**
 * @brief Solid-angle pdf of a reflected direction produced by GgxSampleReflection: G1( V ) D( H ) / ( 4 N.V ).
 */
float GgxReflectionPdf ( const float InCosView, const float InCosNormalHalf, const float InAlpha )
{
    if ( InCosView <= GgxMinCosine || InCosNormalHalf <= GgxMinCosine )
    {
        return 0.0;
    }
    return GgxSmithG1( InCosView, InAlpha ) * GgxDistribution( InCosNormalHalf, InAlpha ) / ( 4.0 * InCosView );
}

/* */

/**
 * @brief Draws a half vector from the distribution of normals visible from InView (Heitz 2018, isotropic).
 * @param InView Unit vector from the surface toward the viewer, above InNormal.
 */
vec3 GgxSampleVisibleNormal ( const vec3 InNormal, const vec3 InView, const float InAlpha, inout FRng InOutRng )
{
    vec3 Tangent;
    vec3 Bitangent;
    BuildOrthonormalBasis( InNormal, Tangent, Bitangent );

    const vec3 LocalView     = vec3( dot( InView, Tangent ), dot( InView, Bitangent ), dot( InView, InNormal ) );
    const vec3 StretchedView = normalize( vec3( InAlpha * LocalView.x, InAlpha * LocalView.y, max( LocalView.z, 0.0 ) ) );

    const float LengthSquared = Square( StretchedView.x ) + Square( StretchedView.y );
    const vec3 Axis1          = LengthSquared > LUMEN_NEARLY_ZERO
                                    ? vec3( -StretchedView.y, StretchedView.x, 0.0 ) * inversesqrt( LengthSquared )
                                    : vec3( 1.0, 0.0, 0.0 );
    const vec3 Axis2          = cross( StretchedView, Axis1 );

    const vec2 Random   = RngNextFloat2( InOutRng );
    const float Radius  = sqrt( Random.x );
    const float Azimuth = LUMEN_TWO_PI * Random.y;
    const float Disc1   = Radius * cos( Azimuth );
    const float Blend   = 0.5 * ( 1.0 + StretchedView.z );
    const float Disc2   = mix( sqrt( max( 1.0 - Square( Disc1 ), 0.0 ) ), Radius * sin( Azimuth ), Blend );

    const vec3 StretchedNormal =
        Axis1 * Disc1 + Axis2 * Disc2 + StretchedView * sqrt( max( 1.0 - Square( Disc1 ) - Square( Disc2 ), 0.0 ) );
    const vec3 LocalNormal =
        normalize( vec3( InAlpha * StretchedNormal.x, InAlpha * StretchedNormal.y, max( StretchedNormal.z, GgxMinCosine ) ) );

    return Tangent * LocalNormal.x + Bitangent * LocalNormal.y + InNormal * LocalNormal.z;
}

/* */

/**
 * @brief Mirrors InView about a visible normal drawn around InNormal. The direction may fall below the
 *        surface, in which case the caller rejects it.
 */
vec3 GgxSampleReflection ( const vec3 InNormal, const vec3 InView, const float InAlpha, inout FRng InOutRng )
{
    return reflect( -InView, GgxSampleVisibleNormal( InNormal, InView, InAlpha, InOutRng ) );
}

#endif // LUMEN_PT_MATERIAL_GGX_GLSL

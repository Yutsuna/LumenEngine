/**
 * @file Ggx.glsl
 * @brief GGX microfacet reflection: half-vector sampling and the matching importance weight.
 */

#ifndef LUMEN_PT_MATERIAL_GGX_GLSL
#define LUMEN_PT_MATERIAL_GGX_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Random/Pcg.glsl>

/** Smallest roughness-squared handled: below it the lobe is a mirror for every practical purpose. */
const float GgxMinAlpha = 1.0e-3;

/** Cosines under this value make the importance weight explode; such samples are discarded. */
const float GgxMinCosine = 1.0e-6;

/**
 * @struct FGgxReflection
 * @brief One sampled reflection. Weight excludes Fresnel, which the caller applies at CosViewHalf.
 */
struct FGgxReflection
{
    vec3 Direction;
    float CosViewHalf;
    float Weight;
    bool bValid;
};

/* */

/**
 * @brief Converts roughness to alpha, clamped to GgxMinAlpha.

 * @param InRoughness The roughness value.
 * @return The alpha value.
 */
float GgxAlphaFromRoughness ( const float InRoughness )
{
    return max( Square( InRoughness ), GgxMinAlpha );
}

/* */

/**
 * @brief Smith masking term for one direction.
 *
 * @param InCosine The cosine of the angle between the normal and the half vector.
 * @param InAlpha The alpha value.
 * @return The masking term.
 */
float GgxSmithG1 ( const float InCosine, const float InAlpha )
{
    const float AlphaSquared = Square( InAlpha );
    return 2.0 * InCosine / ( InCosine + sqrt( AlphaSquared + ( 1.0 - AlphaSquared ) * Square( InCosine ) ) );
}

/* */

/**
 * @brief Half vector distributed as the GGX normal distribution D( h ) cos( theta h ) around InNormal.
 *
 * @param InNormal The normal vector.
 * @param InAlpha The alpha value.
 * @param InOutRng The random number generator.
 * @return The sampled half vector.
 */
vec3 GgxSampleHalfVector ( const vec3 InNormal, const float InAlpha, inout FRng InOutRng )
{
    const vec2 Random    = RngNextFloat2( InOutRng );
    const float Azimuth  = LUMEN_TWO_PI * Random.y;
    const float CosTheta = sqrt( clamp( ( 1.0 - Random.x ) / ( 1.0 + ( Square( InAlpha ) - 1.0 ) * Random.x ), 0.0, 1.0 ) );
    const float SinTheta = sqrt( max( 1.0 - Square( CosTheta ), 0.0 ) );

    vec3 Tangent;
    vec3 Bitangent;
    BuildOrthonormalBasis( InNormal, Tangent, Bitangent );

    return Tangent * ( cos( Azimuth ) * SinTheta ) + Bitangent * ( sin( Azimuth ) * SinTheta ) + InNormal * CosTheta;
}

/* */

/**
 * @brief Samples the half vector, mirrors InView about it, and returns the throughput weight of the reflection.
 * @details With the half vector drawn from D( h ) cos( theta h ), the estimator brdf * cos / pdf reduces to
 *              F * G * ( V.H ) / ( ( N.V ) ( N.H ) )
 *          where G = G1( N.V ) G1( N.L ) is the separable Smith masking-shadowing term. Weight is everything
 *          but F. A sample below the surface, or with a degenerate cosine, comes back with bValid = false.
 * @param InView Unit vector from the surface toward the viewer.
 */
FGgxReflection GgxSampleReflection ( const vec3 InNormal, const vec3 InView, const float InAlpha, inout FRng InOutRng )
{
    FGgxReflection Reflection;
    Reflection.Direction   = vec3( 0.0, 1.0, 0.0 );
    Reflection.CosViewHalf = 0.0;
    Reflection.Weight      = 0.0;
    Reflection.bValid      = false;

    const vec3 HalfVector      = GgxSampleHalfVector( InNormal, InAlpha, InOutRng );
    const vec3 Direction       = reflect( -InView, HalfVector );
    const float CosViewHalf    = dot( InView, HalfVector );
    const float CosNormalView  = dot( InNormal, InView );
    const float CosNormalHalf  = dot( InNormal, HalfVector );
    const float CosNormalLight = dot( InNormal, Direction );
    if ( CosViewHalf <= GgxMinCosine || CosNormalView <= GgxMinCosine || CosNormalHalf <= GgxMinCosine || CosNormalLight <= 0.0 )
    {
        return Reflection;
    }

    const float Shadowing = GgxSmithG1( CosNormalView, InAlpha ) * GgxSmithG1( CosNormalLight, InAlpha );

    Reflection.Direction   = Direction;
    Reflection.CosViewHalf = CosViewHalf;
    Reflection.Weight      = Shadowing * CosViewHalf / ( CosNormalView * CosNormalHalf );
    Reflection.bValid      = true;
    return Reflection;
}

#endif // LUMEN_PT_MATERIAL_GGX_GLSL

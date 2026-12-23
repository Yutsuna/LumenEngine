/**
 * @file Bsdf.glsl
 * @brief Principled surface model: evaluation, pdf and importance sampling of the lobe blend (Lobes.glsl).
 * @details The non-delta lobes (conductor, clearcoat, base specular, diffuse) are evaluated together:
 *          BsdfEvaluate returns f cos and the solid-angle pdf of the whole blend, which is what both
 *          next-event estimation and multiple importance sampling need. A sampled non-delta direction is
 *          weighted by the blend as well (one-sample MIS across lobes), so a sharp lobe sampled where a
 *          broad one dominates cannot produce a firefly. Smooth glass is a delta lobe: it is only reached
 *          through sampling and carries no pdf.
 */

#ifndef LUMEN_PT_MATERIAL_BSDF_GLSL
#define LUMEN_PT_MATERIAL_BSDF_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Random/Pcg.glsl>
#include <Lumen/Sampling/Hemisphere.glsl>

#include <Lumen/PathTracing/Material/BsdfSample.glsl>
#include <Lumen/PathTracing/Material/Fresnel.glsl>
#include <Lumen/PathTracing/Material/Ggx.glsl>
#include <Lumen/PathTracing/Material/Lobes.glsl>
#include <Lumen/PathTracing/Scene/Hit.glsl>
#include <Lumen/PathTracing/Scene/Surface.glsl>

/**
 * Glossy lobes sharper than this alpha are treated like mirrors by next-event estimation: a light sample
 * would land in them with a vanishing probability, so the shadow ray is not worth tracing.
 */
const float BsdfMinLightSamplingAlpha = 4.0e-3;

/** Smallest albedo used to demodulate radiance, so that dark surfaces do not amplify their noise without bound. */
const float BsdfMinDemodulationAlbedo = 0.02;
/** Light a dielectric reflects at grazing angles, relative to what lights its diffuse base: a sky beside a sun. */
const float BsdfSheenShare = 0.15;

/**
 * @brief Whether next-event estimation can contribute at this surface: it has a lobe broad enough to be
 *        hit by a light sample.
 */
bool BsdfAcceptsLightSamples ( const FBsdfLobes InLobes )
{
    return InLobes.Diffuse > 0.0 || ( InLobes.Specular > 0.0 && InLobes.SpecularAlpha >= BsdfMinLightSamplingAlpha ) ||
           ( InLobes.Metal > 0.0 && InLobes.MetalAlpha >= BsdfMinLightSamplingAlpha ) ||
           ( InLobes.Coat > 0.0 && InLobes.CoatAlpha >= BsdfMinLightSamplingAlpha );
}

/* */

/**
 * @brief f cos of the non-delta lobes for the pair ( InView, InLight ), and their solid-angle pdf.
 * @param InView Unit vector from the surface toward the viewer.
 * @param InLight Unit vector from the surface toward the light.
 */
vec3 BsdfEvaluate ( const FHitPoint InPoint,
                    const FSurface InSurface,
                    const FBsdfLobes InLobes,
                    const vec3 InView,
                    const vec3 InLight,
                    out float OutPdf )
{
    OutPdf = 0.0;

    const vec3 Normal    = InPoint.ShadingNormal;
    const float CosView  = dot( Normal, InView );
    const float CosLight = dot( Normal, InLight );
    if ( CosView <= 0.0 || CosLight <= 0.0 || dot( InLight, InPoint.GeometricNormal ) <= 0.0 )
    {
        return vec3( 0.0 );
    }

    const vec3 Half            = SafeNormalize( InView + InLight, Normal );
    const float CosNormalHalf  = dot( Normal, Half );
    const float CosViewHalf    = max( dot( InView, Half ), 0.0 );
    const float DiffuseDensity = CosLight * LUMEN_INV_PI;

    vec3 Value = InSurface.BaseColor * ( InLobes.Diffuse * DiffuseDensity );
    float Pdf  = InLobes.Diffuse * DiffuseDensity;

    if ( InLobes.Metal > 0.0 )
    {
        const float Lobe = GgxReflectionCosine( CosView, CosLight, CosNormalHalf, InLobes.MetalAlpha );
        Value += FresnelSchlick( CosViewHalf, InSurface.BaseColor ) * ( InLobes.Metal * Lobe );
        Pdf += InLobes.Metal * GgxReflectionPdf( CosView, CosNormalHalf, InLobes.MetalAlpha );
    }
    if ( InLobes.Coat > 0.0 )
    {
        const float Lobe   = GgxReflectionCosine( CosView, CosLight, CosNormalHalf, InLobes.CoatAlpha );
        const float Opaque = ( 1.0 - InSurface.Metallic ) * ( 1.0 - InSurface.Transmission );
        Value += vec3( Opaque * InSurface.Clearcoat * FresnelDielectric( CosViewHalf, BsdfCoatIor ) * Lobe );
        Pdf += InLobes.Coat * GgxReflectionPdf( CosView, CosNormalHalf, InLobes.CoatAlpha );
    }
    if ( InLobes.Specular > 0.0 )
    {
        const float Lobe = GgxReflectionCosine( CosView, CosLight, CosNormalHalf, InLobes.SpecularAlpha );
        Value += vec3( InLobes.Base * FresnelDielectric( CosViewHalf, InSurface.Ior ) * Lobe );
        Pdf += InLobes.Specular * GgxReflectionPdf( CosView, CosNormalHalf, InLobes.SpecularAlpha );
    }

    OutPdf = Pdf;
    return Value;
}

/* */

/**
 * @brief Samples the blend for a given hit point and surface.
 * @param InIncoming Unit direction of the ray that reached the surface.
 */
FBsdfSample BsdfSample (
    const FHitPoint InPoint, const FSurface InSurface, const FBsdfLobes InLobes, const vec3 InIncoming, inout FRng InOutRng )
{
    const vec3 View    = -InIncoming;
    const float Choice = RngNextFloat( InOutRng );

    if ( Choice < InLobes.Glass )
    {
        return BsdfSampleGlass( InPoint, InSurface, InIncoming, InOutRng );
    }

    const float Picked = Choice - InLobes.Glass;
    vec3 Direction;
    if ( Picked < InLobes.Metal )
    {
        Direction = GgxSampleReflection( InPoint.ShadingNormal, View, InLobes.MetalAlpha, InOutRng );
    }
    else if ( Picked < InLobes.Metal + InLobes.Coat )
    {
        Direction = GgxSampleReflection( InPoint.ShadingNormal, View, InLobes.CoatAlpha, InOutRng );
    }
    else if ( Picked < InLobes.Metal + InLobes.Coat + InLobes.Specular )
    {
        Direction = GgxSampleReflection( InPoint.ShadingNormal, View, InLobes.SpecularAlpha, InOutRng );
    }
    else
    {
        Direction = SampleCosineHemisphere( InPoint.ShadingNormal, InOutRng );
    }

    FBsdfSample Sample = MakeInvalidBsdfSample();
    float Pdf;
    const vec3 Value = BsdfEvaluate( InPoint, InSurface, InLobes, View, Direction, Pdf );
    if ( Pdf <= LUMEN_MIN_DIVISOR || !IsFinite( Value ) )
    {
        return Sample;
    }

    Sample.Direction     = Direction;
    Sample.Weight        = Value / Pdf;
    Sample.Pdf           = Pdf;
    Sample.bDelta        = false;
    Sample.bTransmission = false;
    Sample.bValid        = true;
    return Sample;
}

/* */

/**
 * @brief Colour that multiplies the incoming light at this surface: what the denoiser divides radiance by
 *        so that it filters illumination only and never blurs the surface colour itself.
 * @details It follows the angle the surface is seen at: a floor loses most of its diffuse light at grazing angles, where
 *          it reflects instead. Lighting kept from another view would otherwise show the brightness of that view.
 */
vec3 BsdfDemodulationAlbedo ( const FSurface InSurface, const float InCosView )
{
    if ( MaxComponent( InSurface.EmittedRadiance ) > 0.0 )
    {
        return vec3( 1.0 );
    }
    const FBsdfLobes Lobes = BsdfMakeLobes( InSurface, InCosView, 0.0 );
    const vec3 Albedo      = InSurface.BaseColor * ( Lobes.Diffuse + Lobes.Glass ) +
                             FresnelSchlick( InCosView, InSurface.BaseColor ) * Lobes.Metal +
                             vec3( BsdfSheenShare * ( Lobes.Specular + Lobes.Coat ) );
    return max( Albedo, vec3( BsdfMinDemodulationAlbedo ) );
}

#endif // LUMEN_PT_MATERIAL_BSDF_GLSL

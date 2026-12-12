/**
 * @file Lobes.glsl
 * @brief The five lobes of the surface model and their selection probabilities.
 * @details The surface is a blend whose weights sum to one:
 *            conductor     Metallic
 *            glass         ( 1 - Metallic ) * Transmission
 *            clearcoat     opaque base * Clearcoat * Fresnel( cos view, 1.5 )
 *            specular      what the coat lets through * Fresnel( cos view, Ior )
 *            diffuse       what remains of the dielectric base
 *          where the opaque base is ( 1 - Metallic ) * ( 1 - Transmission ). Each lobe is picked with
 *          probability equal to its weight. Known limits: glass ignores roughness (always smooth), no
 *          anisotropy, no multiple-scattering compensation of the GGX lobes.
 */

#ifndef LUMEN_PT_MATERIAL_LOBES_GLSL
#define LUMEN_PT_MATERIAL_LOBES_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Random/Pcg.glsl>

#include <Lumen/PathTracing/Material/BsdfSample.glsl>
#include <Lumen/PathTracing/Material/Fresnel.glsl>
#include <Lumen/PathTracing/Material/Ggx.glsl>
#include <Lumen/PathTracing/Scene/Hit.glsl>
#include <Lumen/PathTracing/Scene/Surface.glsl>

const float BsdfCoatIor       = 1.5;
const float BsdfCoatRoughness = 0.05;

/**
 * @struct FBsdfLobes
 * @brief Selection probability and roughness of every lobe of one surface seen from one direction.
 */
struct FBsdfLobes
{
    float Metal;    /**< Probability of the conductor lobe. */
    float Glass;    /**< Probability of the smooth glass lobe (delta). */
    float Coat;     /**< Probability of the clearcoat lobe. */
    float Specular; /**< Probability of the dielectric base specular lobe. */
    float Diffuse;  /**< Probability of the Lambert lobe. */
    float Base;     /**< Opaque base left under the coat: scales the base specular and diffuse lobes. */
    float MetalAlpha;
    float CoatAlpha;
    float SpecularAlpha;
};

/* */

/**
 * @brief Lobe probabilities of InSurface seen at InCosView.
 * @param InAlphaFloor Smallest alpha any glossy lobe may have: raised along a path after a rough bounce
 *        (path regularization) so that light paths a sharp lobe would only find by chance become reachable
 *        by next-event estimation.
 */
FBsdfLobes BsdfMakeLobes ( const FSurface InSurface, const float InCosView, const float InAlphaFloor )
{
    const float Dielectric      = 1.0 - InSurface.Metallic;
    const float Opaque          = Dielectric * ( 1.0 - InSurface.Transmission );
    const float CoatReflectance = InSurface.Clearcoat * FresnelDielectric( InCosView, BsdfCoatIor );
    const float Base            = Opaque * ( 1.0 - CoatReflectance );
    const float SpecularShare   = FresnelDielectric( InCosView, max( InSurface.Ior, 1.0 + LUMEN_MIN_DIVISOR ) );

    FBsdfLobes Lobes;
    Lobes.Metal         = InSurface.Metallic;
    Lobes.Glass         = Dielectric * InSurface.Transmission;
    Lobes.Coat          = Opaque * CoatReflectance;
    Lobes.Specular      = Base * SpecularShare;
    Lobes.Diffuse       = Base * ( 1.0 - SpecularShare );
    Lobes.Base          = Base;
    Lobes.MetalAlpha    = max( GgxAlphaFromRoughness( InSurface.Roughness ), InAlphaFloor );
    Lobes.CoatAlpha     = max( GgxAlphaFromRoughness( BsdfCoatRoughness ), InAlphaFloor );
    Lobes.SpecularAlpha = max( GgxAlphaFromRoughness( InSurface.Roughness ), InAlphaFloor );
    return Lobes;
}

/* */

/**
 * @brief Samples the smooth glass lobe: Fresnel-weighted choice between mirror reflection and refraction.
 * @details The caller picked this lobe with probability InLobes.Glass, which is also its weight: they cancel,
 *          and so do the Fresnel probabilities of reflection and refraction.
 */
FBsdfSample BsdfSampleGlass ( const FHitPoint InPoint, const FSurface InSurface, const vec3 InIncoming, inout FRng InOutRng )
{
    FBsdfSample Sample = MakeInvalidBsdfSample();

    const vec3 Normal       = InPoint.ShadingNormal;
    const float CosIncident = max( dot( Normal, -InIncoming ), 0.0 );
    const float RelativeIor = InPoint.bFrontFace ? InSurface.Ior : 1.0 / InSurface.Ior;
    const float Reflectance = FresnelDielectric( CosIncident, RelativeIor );

    if ( RngNextFloat( InOutRng ) < Reflectance )
    {
        const vec3 Direction = reflect( InIncoming, Normal );
        if ( dot( Direction, InPoint.GeometricNormal ) <= 0.0 )
        {
            return Sample;
        }
        Sample.Direction     = Direction;
        Sample.Weight        = vec3( 1.0 );
        Sample.bTransmission = false;
    }
    else
    {
        const vec3 Direction = refract( InIncoming, Normal, 1.0 / RelativeIor );
        if ( dot( Direction, Direction ) <= LUMEN_NEARLY_ZERO || dot( Direction, InPoint.GeometricNormal ) >= 0.0 )
        {
            return Sample;
        }
        Sample.Direction     = normalize( Direction );
        Sample.Weight        = InSurface.BaseColor;
        Sample.bTransmission = true;
    }

    Sample.Pdf    = 0.0;
    Sample.bDelta = true;
    Sample.bValid = true;
    return Sample;
}

#endif // LUMEN_PT_MATERIAL_LOBES_GLSL

/**
 * @file Bsdf.glsl
 * @brief Principled surface model: stochastic choice between four lobes, one importance sample per call.
 * @details The surface is a blend of lobes whose weights sum to one:
 *            conductor     Metallic
 *            glass         ( 1 - Metallic ) * Transmission
 *            clearcoat     ( 1 - Metallic ) * ( 1 - Transmission ) * Clearcoat * Fresnel( cos view )
 *            diffuse       what remains of the dielectric base
 *          Choosing a lobe with probability equal to its weight makes the weight cancel in the estimator, so each
 *          lobe contributes its own brdf * cos / pdf unmodified. The diffuse lobe is also integrated by next-event
 *          estimation (see DirectLighting.glsl, which scales it with BsdfDiffuseWeight); the others are delta-like
 *          for lights and are only reached through the sampled path, hence bSpecular.
 *          Known limits: glass ignores roughness (always smooth), a dielectric without clearcoat has no
 *          specular lobe, no anisotropy.
 */

#ifndef LUMEN_PT_MATERIAL_BSDF_GLSL
#define LUMEN_PT_MATERIAL_BSDF_GLSL

#include <Lumen/PathTracing/Material/BsdfSample.glsl>
#include <Lumen/PathTracing/Material/Fresnel.glsl>
#include <Lumen/PathTracing/Material/Lobes.glsl>
#include <Lumen/PathTracing/Scene/Hit.glsl>
#include <Lumen/PathTracing/Scene/Surface.glsl>

#include <Lumen/Random/Pcg.glsl>

/**
 * @brief Fraction of the energy reflected by the clearcoat layer at the given view angle.
 */
float BsdfCoatReflectance ( const FSurface InSurface, const float InCosView )
{
    return InSurface.Clearcoat * FresnelDielectric( InCosView, BsdfCoatIor );
}

/* */

/**
 * @brief Weight of the diffuse lobe in the blend; the factor next-event estimation applies to the Lambert brdf.
 */
float BsdfDiffuseWeight ( const FSurface InSurface, const float InCosView )
{
    const float Dielectric = ( 1.0 - InSurface.Metallic ) * ( 1.0 - InSurface.Transmission );
    return Dielectric * ( 1.0 - BsdfCoatReflectance( InSurface, InCosView ) );
}

/* */

/**
 * @brief Samples the BSDF for a given hit point and surface.
 * @param InIncoming Unit direction of the ray that reached the surface.
 */
FBsdfSample BsdfSample ( const FHitPoint InPoint, const FSurface InSurface, const vec3 InIncoming, inout FRng InOutRng )
{
    const vec3 View = -InIncoming;

    if ( RngNextFloat( InOutRng ) < InSurface.Metallic )
    {
        return BsdfSampleConductor( InPoint, InSurface, View, InOutRng );
    }
    if ( RngNextFloat( InOutRng ) < InSurface.Transmission )
    {
        return BsdfSampleGlass( InPoint, InSurface, InIncoming, InOutRng );
    }

    const float CosView         = max( dot( InPoint.ShadingNormal, View ), 0.0 );
    const float CoatReflectance = BsdfCoatReflectance( InSurface, CosView );

    if ( RngNextFloat( InOutRng ) < CoatReflectance )
    {
        return BsdfSampleCoat( InPoint, InSurface, View, CoatReflectance, InOutRng );
    }
    return BsdfSampleDiffuse( InPoint, InSurface, InOutRng );
}

#endif // LUMEN_PT_MATERIAL_BSDF_GLSL

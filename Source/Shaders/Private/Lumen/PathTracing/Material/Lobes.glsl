/**
 * @file Lobes.glsl
 * @brief The four lobes of the surface model, each sampled on its own: conductor, clearcoat, glass, diffuse.
 * @details Every function returns one importance sample whose Weight multiplies the path throughput. The probability
 *          of having picked the lobe is already folded in by the caller (see Bsdf.glsl). Known limits: glass ignores
 *          roughness (always smooth), no anisotropy.
 */

#ifndef LUMEN_PT_MATERIAL_LOBES_GLSL
#define LUMEN_PT_MATERIAL_LOBES_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Random/Pcg.glsl>
#include <Lumen/Sampling/Hemisphere.glsl>

#include <Lumen/PathTracing/Material/BsdfSample.glsl>
#include <Lumen/PathTracing/Material/Fresnel.glsl>
#include <Lumen/PathTracing/Material/Ggx.glsl>
#include <Lumen/PathTracing/Scene/Hit.glsl>
#include <Lumen/PathTracing/Scene/Surface.glsl>

const float BsdfCoatIor       = 1.5;
const float BsdfCoatRoughness = 0.05;

/**
 * @brief Samples a conductor BSDF.
 *
 * @param InPoint The hit point.
 * @param InSurface The surface.
 * @param InView The view direction.
 * @param InOutRng The random number generator.
 * @return The sampled BSDF sample.
 */
FBsdfSample BsdfSampleConductor ( const FHitPoint InPoint, const FSurface InSurface, const vec3 InView, inout FRng InOutRng )
{
    FBsdfSample Sample = MakeInvalidBsdfSample();

    const FGgxReflection Reflection =
        GgxSampleReflection( InPoint.ShadingNormal, InView, GgxAlphaFromRoughness( InSurface.Roughness ), InOutRng );
    if ( !Reflection.bValid || dot( Reflection.Direction, InPoint.GeometricNormal ) <= 0.0 )
    {
        return Sample;
    }

    Sample.Direction = Reflection.Direction;
    Sample.Weight    = FresnelSchlick( Reflection.CosViewHalf, InSurface.BaseColor ) * Reflection.Weight;
    Sample.bSpecular = true;
    Sample.bValid    = true;
    return Sample;
}

/* */

/**
 * @brief Samples a coat BSDF.
 *
 * @param InPoint The hit point.
 * @param InSurface The surface.
 * @param InView The view direction.
 * @param InCoatReflectance The coat reflectance.
 * @param InOutRng The random number generator.
 * @return The sampled BSDF sample.
 */
FBsdfSample BsdfSampleCoat (
    const FHitPoint InPoint, const FSurface InSurface, const vec3 InView, const float InCoatReflectance, inout FRng InOutRng )
{
    FBsdfSample Sample = MakeInvalidBsdfSample();

    const FGgxReflection Reflection =
        GgxSampleReflection( InPoint.ShadingNormal, InView, GgxAlphaFromRoughness( BsdfCoatRoughness ), InOutRng );
    if ( !Reflection.bValid || dot( Reflection.Direction, InPoint.GeometricNormal ) <= 0.0 )
    {
        return Sample;
    }

    /**
     * INFO: The lobe was picked with probability InCoatReflectance;
     *       the Fresnel term at the half vector replaces it.
     */
    const float Fresnel = InSurface.Clearcoat * FresnelDielectric( Reflection.CosViewHalf, BsdfCoatIor );
    Sample.Direction    = Reflection.Direction;
    Sample.Weight       = vec3( Reflection.Weight * Fresnel / max( InCoatReflectance, LUMEN_NEARLY_ZERO ) );
    Sample.bSpecular    = true;
    Sample.bValid       = true;
    return Sample;
}

/* */

/**
 * @brief Samples a glass BSDF.
 *
 * @param InPoint The hit point.
 * @param InSurface The surface.
 * @param InIncoming The incoming direction.
 * @param InOutRng The random number generator.
 * @return The sampled BSDF sample.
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
        /**
         * INFO: The lobe was picked with probability Reflectance,
         *       which is also its Fresnel weight: they cancel.
         */
        const vec3 Direction = reflect( InIncoming, Normal );
        if ( dot( Direction, InPoint.GeometricNormal ) <= 0.0 )
        {
            return Sample;
        }
        Sample.Direction = Direction;
        Sample.Weight    = vec3( 1.0 );
    }
    else
    {
        const vec3 Direction = refract( InIncoming, Normal, 1.0 / RelativeIor );
        if ( dot( Direction, Direction ) <= LUMEN_NEARLY_ZERO || dot( Direction, InPoint.GeometricNormal ) >= 0.0 )
        {
            return Sample;
        }
        Sample.Direction = normalize( Direction );
        Sample.Weight    = InSurface.BaseColor;
    }

    Sample.bSpecular = true;
    Sample.bValid    = true;
    return Sample;
}

/* */

/**
 * @brief Samples a diffuse BSDF.
 *
 * @param InPoint The hit point.
 * @param InSurface The surface.
 * @param InOutRng The random number generator.
 * @return The sampled BSDF sample.
 */
FBsdfSample BsdfSampleDiffuse ( const FHitPoint InPoint, const FSurface InSurface, inout FRng InOutRng )
{
    FBsdfSample Sample = MakeInvalidBsdfSample();

    const vec3 Direction = SampleCosineHemisphere( InPoint.ShadingNormal, InOutRng );
    if ( dot( Direction, InPoint.GeometricNormal ) <= 0.0 )
    {
        return Sample;
    }

    /**
     * INFO: Lambert: brdf * cos / pdf = ( BaseColor / pi ) * cos / ( cos / pi ) = BaseColor.
     */
    Sample.Direction = Direction;
    Sample.Weight    = InSurface.BaseColor;
    Sample.bSpecular = false;
    Sample.bValid    = true;
    return Sample;
}

#endif // LUMEN_PT_MATERIAL_LOBES_GLSL

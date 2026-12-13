/**
 * @file DirectLighting.glsl
 * @brief Next-event estimation: light sampled from a shading point, tested for visibility, weighted by the
 *        surface and by multiple importance sampling against the surface's own sampling.
 */

#ifndef LUMEN_PT_INTEGRATOR_DIRECT_LIGHTING_GLSL
#define LUMEN_PT_INTEGRATOR_DIRECT_LIGHTING_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Geometry/Ray.glsl>
#include <Lumen/Random/Pcg.glsl>

#include <Lumen/PathTracing/Lighting/Clouds.glsl>
#include <Lumen/PathTracing/Lighting/EmissiveLights.glsl>
#include <Lumen/PathTracing/Lighting/LightSample.glsl>
#include <Lumen/PathTracing/Lighting/Sun.glsl>
#include <Lumen/PathTracing/Material/Bsdf.glsl>
#include <Lumen/PathTracing/Material/Lobes.glsl>
#include <Lumen/PathTracing/Scene/Bvh.glsl>
#include <Lumen/PathTracing/Scene/Hit.glsl>
#include <Lumen/PathTracing/Scene/Surface.glsl>

/** Share of the next-event samples given to the sun when emitters can be sampled too. */
const float DirectLightingSunShare = 0.5;

/* */

/**
 * @brief Probability that next-event estimation samples the sun rather than an emitter.
 * @details Each vertex traces a single shadow ray: the light is picked first, and its probability scales the
 *          sample's density, here and wherever a path that reaches the light by surface sampling is weighted
 *          against next-event estimation (SunSamplingPdf, EmitterSamplingPdf).
 */
float SunSelectionProbability ()
{
    const bool bSun      = MaxComponent( Frame.Sun.Irradiance ) > 0.0;
    const bool bEmitters = Frame.Integrator.EmissiveCount > 0u && Frame.Integrator.EmissivePower > 0.0;
    if ( !bEmitters )
    {
        return bSun ? 1.0 : 0.0;
    }
    return bSun ? DirectLightingSunShare : 0.0;
}

/* */

/**
 * @brief Density with which next-event estimation draws a direction inside the sun disc.
 */
float SunSamplingPdf ()
{
    return SunPdf() * SunSelectionProbability();
}

/* */

/**
 * @brief Density with which next-event estimation draws the emitter point that a surface-sampled ray reached.
 */
float EmitterSamplingPdf ( const vec3 InEmittedRadiance, const float InDistance, const float InCosLight )
{
    return EmissiveLightPdf( InEmittedRadiance, InDistance, InCosLight ) * ( 1.0 - SunSelectionProbability() );
}

/* */

/**
 * @brief Contribution of one light sample: zero if the light is behind the surface or occluded.
 * @details Transmissive surfaces on the way attenuate the light instead of blocking it (BvhTransmittance).
 *          The weight balances this strategy against the surface sampling, which may reach the same light.
 * @param InbSun Whether the sample comes from the sun, whose light also crosses the cloud layer.
 */
vec3 ShadowedLightContribution ( const FHitPoint InPoint,
                                 const FSurface InSurface,
                                 const FBsdfLobes InLobes,
                                 const vec3 InView,
                                 const FLightSample InSample,
                                 const bool InbSun )
{
    if ( InSample.Pdf <= 0.0 || dot( InPoint.GeometricNormal, InSample.Direction ) <= 0.0 )
    {
        return vec3( 0.0 );
    }

    float BsdfPdf;
    const vec3 Scattering = BsdfEvaluate( InPoint, InSurface, InLobes, InView, InSample.Direction, BsdfPdf );
    if ( MaxComponent( Scattering ) <= 0.0 )
    {
        return vec3( 0.0 );
    }

    const float Epsilon      = Frame.Integrator.RayEpsilon;
    const float ShadowLength = max( InSample.Distance - 2.0 * Epsilon, 0.0 );
    const FRay ShadowRay = MakeRay( OffsetRayOrigin( InPoint, InSample.Direction ), InSample.Direction, Epsilon, ShadowLength );

    vec3 Transmittance = BvhTransmittance( ShadowRay );
    if ( MaxComponent( Transmittance ) <= 0.0 )
    {
        return vec3( 0.0 );
    }
    if ( InbSun )
    {
        Transmittance *= 1.0 - CloudsOpacity( InPoint.Position, InSample.Direction );
    }

    const float Weight = PowerHeuristic( InSample.Pdf, BsdfPdf );
    return Scattering * InSample.Radiance * Transmittance * ( Weight / InSample.Pdf );
}

/* */

/**
 * @brief Direct light reaching the viewer through the non-delta lobes of the surface: one light sample, the
 *        sun or an emitter (SunSelectionProbability), with one shadow ray.
 * @param InView Unit vector from the surface toward the viewer.
 */
vec3 EstimateDirectLighting (
    const FHitPoint InPoint, const FSurface InSurface, const FBsdfLobes InLobes, const vec3 InView, inout FRng InOutRng )
{
    const float SunProbability = SunSelectionProbability();
    const bool bSun            = RngNextFloat( InOutRng ) < SunProbability;

    FLightSample Sample;
    const bool bSampled = bSun ? SampleSun( InOutRng, Sample ) : SampleEmissiveLight( InPoint.Position, InOutRng, Sample );
    if ( !bSampled )
    {
        return vec3( 0.0 );
    }
    Sample.Pdf *= bSun ? SunProbability : 1.0 - SunProbability;
    return ShadowedLightContribution( InPoint, InSurface, InLobes, InView, Sample, bSun );
}

#endif // LUMEN_PT_INTEGRATOR_DIRECT_LIGHTING_GLSL

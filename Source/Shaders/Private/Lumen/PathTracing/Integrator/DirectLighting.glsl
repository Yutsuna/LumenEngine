/**
 * @file DirectLighting.glsl
 * @brief Next-event estimation: light sampled from a shading point, tested for visibility, weighted by the brdf.
 */

#ifndef LUMEN_PT_INTEGRATOR_DIRECT_LIGHTING_GLSL
#define LUMEN_PT_INTEGRATOR_DIRECT_LIGHTING_GLSL

#include <Lumen/Core/Constants.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Geometry/Ray.glsl>
#include <Lumen/Random/Pcg.glsl>
#include <Lumen/PathTracing/Layout/FrameParams.glsl>
#include <Lumen/PathTracing/Lighting/EmissiveLights.glsl>
#include <Lumen/PathTracing/Lighting/LightSample.glsl>
#include <Lumen/PathTracing/Lighting/Sun.glsl>
#include <Lumen/PathTracing/Material/Bsdf.glsl>
#include <Lumen/PathTracing/Scene/Bvh.glsl>
#include <Lumen/PathTracing/Scene/Hit.glsl>
#include <Lumen/PathTracing/Scene/Surface.glsl>

/**
 * @brief Contribution of one light sample: zero if the light is behind the surface or occluded.
 * @param InBrdf The brdf of the lobe integrated by next-event estimation, already weighted.
 */
vec3 ShadowedLightContribution ( const FHitPoint InPoint, const FLightSample InSample, const vec3 InBrdf )
{
    const float CosSurface = dot( InPoint.ShadingNormal, InSample.Direction );
    if ( CosSurface <= 0.0 || dot( InPoint.GeometricNormal, InSample.Direction ) <= 0.0 )
    {
        return vec3( 0.0 );
    }

    const float Epsilon      = Frame.Integrator.RayEpsilon;
    const float ShadowLength = max( InSample.Distance - 2.0 * Epsilon, 0.0 );
    const FRay ShadowRay     = MakeRay( OffsetRayOrigin( InPoint, InSample.Direction ), InSample.Direction, Epsilon, ShadowLength );
    if ( BvhIsOccluded( ShadowRay ) )
    {
        return vec3( 0.0 );
    }

    return InBrdf * InSample.Radiance * ( CosSurface * InSample.InversePdf );
}

/* */

/**
 * @brief Direct light reaching the viewer through the diffuse lobe of the surface: one sun sample and one
 *        emissive sample, each with its own shadow ray.
 * @param InView Unit vector from the surface toward the viewer.
 */
vec3 EstimateDirectLighting ( const FHitPoint InPoint, const FSurface InSurface, const vec3 InView, inout FRng InOutRng )
{
    const float CosView       = max( dot( InPoint.ShadingNormal, InView ), 0.0 );
    const float DiffuseWeight = BsdfDiffuseWeight( InSurface, CosView );
    if ( DiffuseWeight <= 0.0 )
    {
        return vec3( 0.0 );
    }

    const vec3 Brdf = InSurface.BaseColor * ( LUMEN_INV_PI * DiffuseWeight );

    vec3 Radiance = vec3( 0.0 );
    FLightSample Sample;
    if ( SampleSun( InOutRng, Sample ) )
    {
        Radiance += ShadowedLightContribution( InPoint, Sample, Brdf );
    }
    if ( SampleEmissiveLight( InPoint.Position, InOutRng, Sample ) )
    {
        Radiance += ShadowedLightContribution( InPoint, Sample, Brdf );
    }
    return Radiance;
}

#endif // LUMEN_PT_INTEGRATOR_DIRECT_LIGHTING_GLSL

/**
 * @file DirectLighting.glsl
 * @brief Next-event estimation: light sampled from a shading point, weighted by the surface and by multiple
 *        importance sampling against the surface's own sampling.
 */

#ifndef LUMEN_PT_INTEGRATOR_DIRECT_LIGHTING_GLSL
#define LUMEN_PT_INTEGRATOR_DIRECT_LIGHTING_GLSL

#include <Lumen/Color/Luminance.glsl>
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
/** Emitter points the first vertex of a path compares before it traces a shadow ray toward one of them. */
const int DirectLightingFirstCandidates = 4;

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
 * @brief Emitter points a vertex compares: several at the first vertex that samples the lights, whose light the viewer sees.
 */
int EmitterCandidateCount ( const bool InbFirstVertex )
{
    return InbFirstVertex ? DirectLightingFirstCandidates : 1;
}

/* */

/**
 * @brief Density with which next-event estimation draws the emitter point that a surface-sampled ray reached, summed over
 *        the points the vertex compares.
 */
float EmitterSamplingPdf ( const vec3 InEmittedRadiance,
                           const float InDistance,
                           const float InCosLight,
                           const int InCandidateCount )
{
    return EmissiveLightPdf( InEmittedRadiance, InDistance, InCosLight ) * ( 1.0 - SunSelectionProbability() ) *
           float( InCandidateCount );
}

/* */

/**
 * @struct FShadowedLight
 * @brief Light sample whose visibility is still to be tested.
 */
struct FShadowedLight
{
    vec3 Contribution; /**< Light reaching the viewer if nothing stands in the way; black when nothing has to be traced. */
    FRay Ray;          /**< Segment to test (BvhBeginWalk, transmittance query). */
};

/* */

/**
 * @brief Direct light reaching the viewer through the non-delta lobes of the surface: one light sample, the sun or an
 *        emitter (SunSelectionProbability), and the shadow ray it depends on.
 * @details Transmissive surfaces on the way attenuate the light instead of blocking it. The weight balances this
 *          strategy against the surface sampling, which may reach the same light. The ray is left to the caller,
 *          which walks it together with the rays of the neighbouring paths.
 * @param InView Unit vector from the surface toward the viewer.
 * @param InbPickSun Which kind of light to sample when InbForcePick is set and both exist, instead of drawing it.
 *        The caller must pick each kind half of the time over the samples of a pixel.
 */
FShadowedLight SampleDirectLighting ( const FHitPoint InPoint,
                                      const FSurface InSurface,
                                      const FBsdfLobes InLobes,
                                      const vec3 InView,
                                      const bool InbForcePick,
                                      const bool InbPickSun,
                                      inout FRng InOutRng )
{
    FShadowedLight Light;
    Light.Contribution = vec3( 0.0 );

    Light.Ray = MakeRay( InPoint.Position, InPoint.GeometricNormal, 0.0, 0.0 );

    const float SunProbability = SunSelectionProbability();
    const float Draw           = RngNextFloat( InOutRng );
    const bool bBothKinds      = SunProbability > 0.0 && SunProbability < 1.0;
    const bool bSun            = InbForcePick && bBothKinds ? InbPickSun : Draw < SunProbability;

    /**
     * INFO: Half of an emitter faces away from the surface and its rim hardly lights it: a single point drawn on it is
     *       mostly noise. Several points are drawn and one is kept in proportion to the light it would bring: the average
     *       of their light stands for it, so that only what stands in the way is still left to chance.
     */
    const int CandidateCount    = bSun ? 1 : EmitterCandidateCount( InbForcePick );
    const float KindProbability = bSun ? SunProbability : 1.0 - SunProbability;
    float TotalLuminance        = 0.0;
    for ( int Candidate = 0; Candidate < CandidateCount; Candidate++ )
    {
        FLightSample Sample;
        const bool bSampled = bSun ? SampleSun( InOutRng, Sample ) : SampleEmissiveLight( InPoint.Position, InOutRng, Sample );
        Sample.Pdf *= KindProbability;
        if ( !bSampled || Sample.Pdf <= 0.0 || dot( InPoint.GeometricNormal, Sample.Direction ) <= 0.0 )
        {
            continue;
        }

        float BsdfPdf;
        const vec3 Scattering = BsdfEvaluate( InPoint, InSurface, InLobes, InView, Sample.Direction, BsdfPdf );
        const vec3 Contribution =
            Scattering * Sample.Radiance * ( PowerHeuristic( Sample.Pdf * float( CandidateCount ), BsdfPdf ) / Sample.Pdf );
        const float CandidateLuminance = Luminance( Contribution );
        if ( CandidateLuminance <= 0.0 )
        {
            continue;
        }

        TotalLuminance += CandidateLuminance;
        if ( CandidateCount == 1 || RngNextFloat( InOutRng ) * TotalLuminance < CandidateLuminance )
        {
            const float Epsilon      = Frame.Integrator.RayEpsilon;
            const float ShadowLength = max( Sample.Distance - 2.0 * Epsilon, 0.0 );
            Light.Contribution       = Contribution / CandidateLuminance;
            Light.Ray = MakeRay( OffsetRayOrigin( InPoint, Sample.Direction ), Sample.Direction, Epsilon, ShadowLength );
        }
    }

    const float CloudsLight =
        bSun && TotalLuminance > 0.0 ? 1.0 - CloudsOpacity( InPoint.Position, Light.Ray.Direction, 0.0 ) : 1.0;
    Light.Contribution *= TotalLuminance * CloudsLight / float( CandidateCount );
    return Light;
}

#endif // LUMEN_PT_INTEGRATOR_DIRECT_LIGHTING_GLSL

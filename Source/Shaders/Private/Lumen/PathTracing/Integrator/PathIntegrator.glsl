/**
 * @file PathIntegrator.glsl
 * @brief Unidirectional path tracer: one radiance sample per call.
 */

#ifndef LUMEN_PT_INTEGRATOR_PATH_INTEGRATOR_GLSL
#define LUMEN_PT_INTEGRATOR_PATH_INTEGRATOR_GLSL

#include <Lumen/Color/Luminance.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Geometry/Ray.glsl>
#include <Lumen/Random/Pcg.glsl>

#include <Lumen/PathTracing/Integrator/Camera.glsl>
#include <Lumen/PathTracing/Integrator/DirectLighting.glsl>
#include <Lumen/PathTracing/Integrator/PrimarySurface.glsl>
#include <Lumen/PathTracing/Lighting/EmissiveLights.glsl>
#include <Lumen/PathTracing/Lighting/LightSample.glsl>
#include <Lumen/PathTracing/Lighting/Sky.glsl>
#include <Lumen/PathTracing/Lighting/Sun.glsl>
#include <Lumen/PathTracing/Material/Bsdf.glsl>
#include <Lumen/PathTracing/Material/Lobes.glsl>
#include <Lumen/PathTracing/Scene/Bvh.glsl>
#include <Lumen/PathTracing/Scene/Hit.glsl>
#include <Lumen/PathTracing/Scene/Surface.glsl>

/**
 * Survival never exceeds one: a lossless path (mirror, clear glass) is never killed, MaxBounces alone bounds it.
 */
const float RussianRouletteMinSurvival = 0.05;
const float RussianRouletteMaxSurvival = 1.0;

/**
 * @struct FFirstHit
 * @brief What the camera ray of a path met.
 */
struct FFirstHit
{
    vec3 Normal;    /**< Shading normal. */
    float Distance; /**< Distance from the camera; 0 for the sky. */
    bool bThrough;  /**< Whether the denoiser looks through that surface, to what it reflects or refracts. */
};

/**
 * @struct FPath
 * @brief State of one path between two of its rays.
 */
struct FPath
{
    vec3 Radiance;     /**< Light gathered so far. */
    vec3 Throughput;   /**< Share of the light arriving at the current vertex that reaches the camera. */
    vec3 PendingLight; /**< Light added if the shadow ray being walked finds nothing in its way. */
    vec3 NextOrigin;   /**< Ray to walk after that shadow ray, when bContinues is set. */
    vec3 NextDirection;
    float ScatterPdf;    /**< Density of the direction the current ray was sampled with. */
    int LightCandidates; /**< Emitter points the vertex the current ray left compared (EmitterCandidateCount). */
    float AlphaFloor;    /**< Least roughness of the lobes met from here on (ShadeVertex). */
    uint Bounce;
    bool bContinues;
    bool bScatterLightSampled; /**< The vertex the current ray left also sampled the lights (LightHitWeight). */
    bool bAnyLightSampled;     /**< An earlier vertex did. */
};

/* */

/**
 * @brief Caps the luminance of light gathered after the first scattering, keeping its hue. Light seen directly
 *        or lighting the primary surface directly is never changed.
 */
vec3 ClampIndirectContribution ( const vec3 InContribution, const uint InBounce )
{
    if ( InBounce == 0u || !IsFinite( InContribution ) )
    {
        return IsFinite( InContribution ) ? InContribution : vec3( 0.0 );
    }
    const float ContributionLuminance = Luminance( InContribution );
    if ( ContributionLuminance > Frame.Integrator.MaxRadiance )
    {
        return InContribution * ( Frame.Integrator.MaxRadiance / ContributionLuminance );
    }
    return InContribution;
}

/* */

/**
 * @brief Share of a light that a path reaching it by surface sampling accounts for.
 * @details Next-event estimation and surface sampling can both reach the sun and the emitters. When the vertex
 *          the ray left ran next-event estimation and sampled a non-delta lobe, both strategies are weighted by
 *          the power heuristic. When it did not, the path alone finds the light, unless an earlier vertex ran
 *          next-event estimation: the light then went through glass after a diffuse bounce, which the
 *          transmissive shadow rays already account for (Bvh.glsl).
 */
float LightHitWeight ( const bool InbScatterLightSampled,
                       const float InScatterPdf,
                       const float InLightPdf,
                       const bool InbAnyLightSampled )
{
    if ( InbScatterLightSampled )
    {
        return PowerHeuristic( InScatterPdf, InLightPdf );
    }
    return InbAnyLightSampled ? 0.0 : 1.0;
}

/* */

/**
 * @brief Walk along the ray that leaves the last vertex.
 */
FBvhWalk BeginNextRay ( const FPath InPath )
{
    return BvhBeginWalk( MakeRay( InPath.NextOrigin, InPath.NextDirection, Frame.Integrator.RayEpsilon, LUMEN_FAR_DISTANCE ),
                         false );
}

/* */

/**
 * @brief Shades the vertex the walked ray reached and prepares the rays that leave it.
 * @details Every vertex with a lobe broad enough runs next-event estimation toward the sun and the emitters,
 *          and the path it then samples may reach the same lights: both are weighted by multiple importance
 *          sampling (LightHitWeight). MaxBounces bounds the number of surface interactions evaluated, the
 *          primary hit included. The ray leaving the last of them is still traced, so the sky or the emitter
 *          it reaches is counted; it scatters no further.
 * @return Whether InOutWalk holds another ray to walk.
 */
bool ShadeVertex ( inout FPath InOutPath,
                   inout FBvhWalk InOutWalk,
                   const bool InbFirstLightIsSun,
                   inout FRng InOutRng,
                   inout FFirstHit InOutFirstHit )
{
    const FRay Ray = InOutWalk.Ray;
    if ( !InOutWalk.Hit.bFound )
    {
        const float SunWeight =
            LightHitWeight( InOutPath.bScatterLightSampled, InOutPath.ScatterPdf, SunSamplingPdf(), InOutPath.bAnyLightSampled );
        const float ConeAngle = InOutPath.Bounce == 0u ? PrimaryConeAngle() : 0.0;
        const vec3 Sky        = SkyRadiance( Ray.Origin, Ray.Direction, ConeAngle, SunWeight );
        InOutPath.Radiance += ClampIndirectContribution( InOutPath.Throughput * Sky, InOutPath.Bounce );
        return false;
    }

    const FHitPoint Point  = ResolveHitPoint( Ray, InOutWalk.Hit );
    const FSurface Surface = LoadSurface( Point.SurfaceIndex );
    if ( InOutPath.Bounce == 0u )
    {
        InOutFirstHit.Normal   = Point.ShadingNormal;
        InOutFirstHit.Distance = InOutWalk.Hit.Distance;
        InOutFirstHit.bThrough = IsPrimarySpecular( Surface );
    }

    if ( Point.bFrontFace && MaxComponent( Surface.EmittedRadiance ) > 0.0 )
    {
        const float CosLight = dot( Point.GeometricNormal, -Ray.Direction );
        const float LightPdf =
            InOutPath.bScatterLightSampled
                ? EmitterSamplingPdf( Surface.EmittedRadiance, InOutWalk.Hit.Distance, CosLight, InOutPath.LightCandidates )
                : 0.0;
        const float Weight =
            LightHitWeight( InOutPath.bScatterLightSampled, InOutPath.ScatterPdf, LightPdf, InOutPath.bAnyLightSampled );
        InOutPath.Radiance +=
            ClampIndirectContribution( InOutPath.Throughput * Surface.EmittedRadiance * Weight, InOutPath.Bounce );
    }
    if ( InOutPath.Bounce >= min( Frame.Integrator.MaxBounces, LUMEN_PT_MAX_BOUNCES_LIMIT ) )
    {
        return false;
    }

    const vec3 View          = -Ray.Direction;
    const FBsdfLobes Lobes   = BsdfMakeLobes( Surface, max( dot( Point.ShadingNormal, View ), 0.0 ), InOutPath.AlphaFloor );
    const bool bLightSampled = BsdfAcceptsLightSamples( Lobes );
    const bool bFirstVertex  = !InOutPath.bAnyLightSampled;
    FShadowedLight Light;
    Light.Contribution = vec3( 0.0 );
    if ( bLightSampled )
    {
        Light = SampleDirectLighting( Point, Surface, Lobes, View, bFirstVertex, InbFirstLightIsSun, InOutRng );
    }
    InOutPath.PendingLight = InOutPath.Throughput * Light.Contribution;

    const FBsdfSample Bsdf = BsdfSample( Point, Surface, Lobes, Ray.Direction, InOutRng );
    InOutPath.bContinues   = Bsdf.bValid;
    if ( Bsdf.bValid )
    {
        InOutPath.Throughput *= Bsdf.Weight;
        InOutPath.ScatterPdf           = Bsdf.Pdf;
        InOutPath.LightCandidates      = EmitterCandidateCount( bFirstVertex );
        InOutPath.bScatterLightSampled = bLightSampled && !Bsdf.bDelta;
        InOutPath.bAnyLightSampled     = InOutPath.bAnyLightSampled || bLightSampled;
        if ( InOutPath.bScatterLightSampled )
        {
            /**
             * INFO: Path regularization: once a path has scattered off a rough lobe, every glossy lobe it meets afterwards
             *       is at least this rough. Light that only a sharp reflection seen from a rough surface could find would
             *       otherwise be found by chance, a few paths in a million, each of them a firefly.
             */
            InOutPath.AlphaFloor = max( InOutPath.AlphaFloor, Frame.Sampling.Regularization );
        }
        InOutPath.NextOrigin    = OffsetRayOrigin( Point, Bsdf.Direction );
        InOutPath.NextDirection = Bsdf.Direction;

        if ( InOutPath.Bounce >= Frame.Integrator.RussianRouletteDepth )
        {
            const float Survival =
                clamp( MaxComponent( InOutPath.Throughput ), RussianRouletteMinSurvival, RussianRouletteMaxSurvival );
            InOutPath.bContinues = RngNextFloat( InOutRng ) <= Survival;
            InOutPath.Throughput /= Survival;
        }
    }

    if ( MaxComponent( InOutPath.PendingLight ) > 0.0 )
    {
        InOutWalk = BvhBeginWalk( Light.Ray, true );
        return true;
    }
    InOutPath.Bounce++;
    if ( InOutPath.bContinues )
    {
        InOutWalk = BeginNextRay( InOutPath );
        return true;
    }
    return false;
}

/* */

/**
 * @brief Radiance carried back along InPrimaryRay by one random path.
 * @param InbFirstLightIsSun Kind of light the first vertex samples when the scene has both (SampleDirectLighting).
 */
vec3 PathTraceRadiance ( const FRay InPrimaryRay, const bool InbFirstLightIsSun, inout FRng InOutRng, out FFirstHit OutFirstHit )
{
    OutFirstHit.Normal   = -InPrimaryRay.Direction;
    OutFirstHit.Distance = 0.0;
    OutFirstHit.bThrough = false;

    FPath Path;
    Path.Radiance             = vec3( 0.0 );
    Path.Throughput           = vec3( 1.0 );
    Path.PendingLight         = vec3( 0.0 );
    Path.NextOrigin           = InPrimaryRay.Origin;
    Path.NextDirection        = InPrimaryRay.Direction;
    Path.ScatterPdf           = 0.0;
    Path.LightCandidates      = 1;
    Path.AlphaFloor           = 0.0;
    Path.Bounce               = 0u;
    Path.bContinues           = true;
    Path.bScatterLightSampled = false;
    Path.bAnyLightSampled     = false;

    FBvhWalk Walk = BvhBeginWalk( InPrimaryRay, false );
    bool bWalking = true;
    while ( bWalking )
    {
        /**
         * INFO: A finished shadow ray hands over to the next ray of its path inside this loop: the invocations of a
         *       group leave it together, so shading, the expensive part, runs for all of them at once.
         */
        while ( !Walk.bDone )
        {
            BvhAdvanceWalk( Walk );
            if ( Walk.bDone && Walk.bTransmittance )
            {
                Path.Radiance += ClampIndirectContribution( Path.PendingLight * Walk.Transmittance, Path.Bounce );
                Path.Bounce++;
                if ( Path.bContinues )
                {
                    Walk = BeginNextRay( Path );
                }
            }
        }
        bWalking = Path.bContinues && ShadeVertex( Path, Walk, InbFirstLightIsSun, InOutRng, OutFirstHit );
    }
    return SanitizeRadiance( Path.Radiance );
}

#endif // LUMEN_PT_INTEGRATOR_PATH_INTEGRATOR_GLSL

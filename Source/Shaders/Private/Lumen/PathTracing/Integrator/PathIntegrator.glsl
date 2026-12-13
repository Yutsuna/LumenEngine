/**
 * @file PathIntegrator.glsl
 * @brief Unidirectional path tracer: one radiance sample per call, plus the surface the denoiser filters it on.
 */

#ifndef LUMEN_PT_INTEGRATOR_PATH_INTEGRATOR_GLSL
#define LUMEN_PT_INTEGRATOR_PATH_INTEGRATOR_GLSL

#include <Lumen/Color/Luminance.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Geometry/Ray.glsl>
#include <Lumen/Random/Pcg.glsl>

#include <Lumen/PathTracing/Integrator/DirectLighting.glsl>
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
 * Path regularization: once a path has scattered off a rough lobe, every glossy lobe it meets afterwards is at
 * least this rough (alpha). Light that only a sharp reflection seen from a rough surface could find would
 * otherwise be found by chance, a few paths in a million, each of them a firefly.
 */
const float PathRegularizationAlpha = 0.1;

/** Primary conductors at most this rough (alpha) are mirrors for the denoiser: it filters what they reflect. */
const float PrimaryMirrorAlpha = 0.01;

/** Most mirror or glass interfaces the denoiser looks through to find the surface a pixel shows. */
const uint PrimaryMaxSpecularHops = 3u;

/** Conductor lobes at least this rough (alpha) blur their reflection enough to look the same from nearby views. */
const float PrimaryGlossyAlpha = 0.25;

/** How much of a clear coat's look follows the view: its reflection is sharp but weak away from grazing angles. */
const float PrimaryCoatViewDependence = 0.5;

/**
 * @struct FPrimarySurface
 * @brief Surface whose lighting a pixel shows: the first hit, or what a mirror or clear glass shows of the scene.
 * @details The denoiser filters lighting between pixels showing the same surface, and reprojects history
 *          through the position at Distance along the camera ray (behind the mirror for a reflection).
 */
struct FPrimarySurface
{
    vec3 Normal;           /**< Shading normal of that surface, facing the ray that reached it. */
    float Distance;        /**< Length of the camera ray unfolded through mirrors and glass; 0 for the sky. */
    vec3 Albedo;           /**< Colour the lighting is divided by before filtering and multiplied by afterwards. */
    float ViewDependence;  /**< 0 when the lighting looks the same from any view, 1 when it moves with the view. */
    float LightDependence; /**< 0 when the surface scatters light evenly, 1 when it mirrors the lights' shape. */
    float GlossAlpha;      /**< GGX alpha of its sharpest reflection: the narrower, the faster it slides as the view turns. */
    bool bShowsSky;        /**< The camera ray reaches the sky, directly or through mirrors and glass. */
};

/* */

/**
 * @brief Replaces a non-finite sample by black and caps the others: one NaN or one firefly must not be able
 *        to poison the running average of a pixel for good.
 */
vec3 SanitizeRadiance ( const vec3 InRadiance )
{
    if ( !IsFinite( InRadiance ) )
    {
        return vec3( 0.0 );
    }
    return clamp( InRadiance, vec3( 0.0 ), vec3( Frame.Integrator.MaxRadiance ) );
}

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
 * @brief Whether the denoiser looks through this surface: a mirror-like conductor or clear glass.
 */
bool IsPrimarySpecular ( const FSurface InSurface )
{
    const bool bMirror = InSurface.Metallic >= 0.5 && GgxAlphaFromRoughness( InSurface.Roughness ) <= PrimaryMirrorAlpha;
    return bMirror || InSurface.Transmission >= 0.5;
}

/* */

/**
 * @brief How much the light a surface sends toward the camera changes when the camera moves: sharp reflections
 *        slide over the surface, so their history must not be reprojected as if they were painted on it.
 */
float SurfaceViewDependence ( const FSurface InSurface )
{
    const float Sharpness =
        1.0 - smoothstep( PrimaryMirrorAlpha, PrimaryGlossyAlpha, GgxAlphaFromRoughness( InSurface.Roughness ) );
    const float Reflection = max( InSurface.Metallic * Sharpness, InSurface.Clearcoat * PrimaryCoatViewDependence );
    return Saturate( max( Reflection, InSurface.Transmission ) );
}

/* */

/**
 * @brief GGX alpha of the sharpest reflection a surface shows: conductors and opaque dielectrics alike reflect
 *        through a lobe of the surface roughness (a rough floor still shows a highlight under a bright light, and
 *        a strong sheen at grazing angles), a clear coat adds a sharper one.
 */
float SurfaceGlossAlpha ( const FSurface InSurface )
{
    const float Alpha = GgxAlphaFromRoughness( InSurface.Roughness );
    return InSurface.Clearcoat > 0.0 ? min( Alpha, GgxAlphaFromRoughness( BsdfCoatRoughness ) ) : Alpha;
}

/* */

/**
 * @brief Follows the camera ray through mirrors and clear glass, deterministically (refraction is preferred over
 *        reflection in glass), to the surface the pixel shows. Extra rays are only traced for those surfaces.
 */
FPrimarySurface ResolvePrimarySurface ( const FRay InRay, const FHit InHit, const FHitPoint InPoint, const FSurface InSurface )
{
    FHitPoint Point  = InPoint;
    FSurface Surface = InSurface;
    vec3 Direction   = InRay.Direction;
    float Distance   = InHit.Distance;
    vec3 Tint        = vec3( 1.0 );
    bool bRefracted  = false;
    bool bShowsSky   = false;

    for ( uint Hop = 0u; Hop < PrimaryMaxSpecularHops; Hop++ )
    {
        if ( !IsPrimarySpecular( Surface ) )
        {
            break;
        }

        vec3 Next = reflect( Direction, Point.ShadingNormal );
        if ( Surface.Transmission >= 0.5 )
        {
            const float RelativeIor = Point.bFrontFace ? Surface.Ior : 1.0 / Surface.Ior;
            const vec3 Refracted    = refract( Direction, Point.ShadingNormal, 1.0 / RelativeIor );
            if ( dot( Refracted, Refracted ) > LUMEN_NEARLY_ZERO )
            {
                Next       = normalize( Refracted );
                bRefracted = true;
            }
        }

        const FRay Ray = MakeRay( OffsetRayOrigin( Point, Next ), Next, Frame.Integrator.RayEpsilon, LUMEN_FAR_DISTANCE );
        FHit Hit;
        if ( !BvhTraceClosest( Ray, Hit ) )
        {
            bShowsSky = true;
            break;
        }

        Tint *= Surface.BaseColor;
        Distance += Hit.Distance;
        Direction = Next;
        Point     = ResolveHitPoint( Ray, Hit );
        Surface   = LoadSurface( Point.SurfaceIndex );
    }

    FPrimarySurface Primary;
    Primary.Normal   = Point.ShadingNormal;
    Primary.Distance = Distance;
    Primary.Albedo   = max( Tint * BsdfDemodulationAlbedo( Surface ), vec3( BsdfMinDemodulationAlbedo ) );

    /**
     * INFO: A mirror is unfolded exactly (the point behind it moves like a real one), a refraction is not: what a
     *       pixel sees through glass moves with the view whatever the surface behind it.
     */
    Primary.LightDependence = SurfaceViewDependence( Surface );
    Primary.ViewDependence  = bRefracted ? 1.0 : Primary.LightDependence;
    Primary.GlossAlpha      = SurfaceGlossAlpha( Surface );
    Primary.bShowsSky       = bShowsSky;
    return Primary;
}

/* */

/**
 * @brief Radiance carried back along InPrimaryRay by one random path.
 * @details Every vertex with a lobe broad enough runs next-event estimation toward the sun and the emitters,
 *          and the path it then samples may reach the same lights: both are weighted by multiple importance
 *          sampling (LightHitWeight). MaxBounces bounds the number of surface interactions evaluated, the
 *          primary hit included. The ray leaving the last of them is still traced, so the sky or the emitter
 *          it reaches is counted; it scatters no further.
 * @param OutPrimary Surface the pixel shows, for the denoiser.
 */
vec3 PathTraceRadiance ( const FRay InPrimaryRay, inout FRng InOutRng, out FPrimarySurface OutPrimary )
{
    OutPrimary.Normal          = -InPrimaryRay.Direction;
    OutPrimary.Distance        = 0.0;
    OutPrimary.Albedo          = vec3( 1.0 );
    OutPrimary.ViewDependence  = 0.0;
    OutPrimary.LightDependence = 0.0;
    OutPrimary.GlossAlpha      = 1.0;
    OutPrimary.bShowsSky       = true;

    vec3 Radiance             = vec3( 0.0 );
    vec3 Throughput           = vec3( 1.0 );
    FRay Ray                  = InPrimaryRay;
    float ScatterPdf          = 0.0;
    bool bScatterLightSampled = false;
    bool bAnyLightSampled     = false;
    float AlphaFloor          = 0.0;

    const uint BounceLimit = min( Frame.Integrator.MaxBounces, LUMEN_PT_MAX_BOUNCES_LIMIT );
    for ( uint Bounce = 0u; Bounce <= BounceLimit; Bounce++ )
    {
        FHit Hit;
        if ( !BvhTraceClosest( Ray, Hit ) )
        {
            const float SunWeight = LightHitWeight( bScatterLightSampled, ScatterPdf, SunSamplingPdf(), bAnyLightSampled );
            Radiance += ClampIndirectContribution( Throughput * SkyRadiance( Ray.Origin, Ray.Direction, SunWeight ), Bounce );
            break;
        }

        const FHitPoint Point  = ResolveHitPoint( Ray, Hit );
        const FSurface Surface = LoadSurface( Point.SurfaceIndex );
        if ( Bounce == 0u )
        {
            OutPrimary = ResolvePrimarySurface( Ray, Hit, Point, Surface );
        }

        if ( Point.bFrontFace && MaxComponent( Surface.EmittedRadiance ) > 0.0 )
        {
            const float CosLight = dot( Point.GeometricNormal, -Ray.Direction );
            const float LightPdf =
                bScatterLightSampled ? EmitterSamplingPdf( Surface.EmittedRadiance, Hit.Distance, CosLight ) : 0.0;
            const float Weight = LightHitWeight( bScatterLightSampled, ScatterPdf, LightPdf, bAnyLightSampled );
            Radiance += ClampIndirectContribution( Throughput * Surface.EmittedRadiance * Weight, Bounce );
        }
        if ( Bounce == BounceLimit )
        {
            break;
        }

        const vec3 View          = -Ray.Direction;
        const FBsdfLobes Lobes   = BsdfMakeLobes( Surface, max( dot( Point.ShadingNormal, View ), 0.0 ), AlphaFloor );
        const bool bLightSampled = BsdfAcceptsLightSamples( Lobes );
        if ( bLightSampled )
        {
            Radiance +=
                ClampIndirectContribution( Throughput * EstimateDirectLighting( Point, Surface, Lobes, View, InOutRng ), Bounce );
        }

        const FBsdfSample Bsdf = BsdfSample( Point, Surface, Lobes, Ray.Direction, InOutRng );
        if ( !Bsdf.bValid )
        {
            break;
        }

        Throughput *= Bsdf.Weight;
        ScatterPdf           = Bsdf.Pdf;
        bScatterLightSampled = bLightSampled && !Bsdf.bDelta;
        bAnyLightSampled     = bAnyLightSampled || bLightSampled;
        if ( bScatterLightSampled )
        {
            AlphaFloor = max( AlphaFloor, PathRegularizationAlpha );
        }
        Ray =
            MakeRay( OffsetRayOrigin( Point, Bsdf.Direction ), Bsdf.Direction, Frame.Integrator.RayEpsilon, LUMEN_FAR_DISTANCE );

        if ( Bounce >= Frame.Integrator.RussianRouletteDepth )
        {
            const float Survival = clamp( MaxComponent( Throughput ), RussianRouletteMinSurvival, RussianRouletteMaxSurvival );
            if ( RngNextFloat( InOutRng ) > Survival )
            {
                break;
            }
            Throughput /= Survival;
        }
    }

    return SanitizeRadiance( Radiance );
}

#endif // LUMEN_PT_INTEGRATOR_PATH_INTEGRATOR_GLSL

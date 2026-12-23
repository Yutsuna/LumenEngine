/**
 * @file PrimarySurface.glsl
 * @brief Surface a pixel shows: what its lighting is divided by, filtered along and reprojected with.
 */

#ifndef LUMEN_PT_INTEGRATOR_PRIMARY_SURFACE_GLSL
#define LUMEN_PT_INTEGRATOR_PRIMARY_SURFACE_GLSL

#include <Lumen/Core/Math.glsl>
#include <Lumen/Geometry/Ray.glsl>

#include <Lumen/PathTracing/Integrator/Camera.glsl>
#include <Lumen/PathTracing/Lighting/Sky.glsl>
#include <Lumen/PathTracing/Material/Bsdf.glsl>
#include <Lumen/PathTracing/Material/Lobes.glsl>
#include <Lumen/PathTracing/Scene/Bvh.glsl>
#include <Lumen/PathTracing/Scene/Hit.glsl>
#include <Lumen/PathTracing/Scene/Surface.glsl>
#include <Lumen/PathTracing/Storage/ShownLighting.glsl>

/** Primary conductors at most this rough (alpha) are mirrors for the denoiser: it filters what they reflect. */
const float PrimaryMirrorAlpha = 0.01;

/** Width of the cone a mirror reflects a ray into, in alphas of its lobe. */
const float MirrorConeAlphas = 4.0;

/** Most mirror or glass interfaces the denoiser looks through to find the surface a pixel shows. */
const uint PrimaryMaxSpecularHops = 3u;

/** Conductor lobes at least this rough (alpha) blur their reflection enough to look the same from nearby views. */
const float PrimaryGlossyAlpha = 0.25;

/** How much of a clear coat's look follows the view: its reflection is sharp but weak away from grazing angles. */
const float PrimaryCoatViewDependence = 0.5;

/** Surfaces whose light dependence reaches this mirror the sun sharply enough to be treated like the sky. */
const float PrimarySharpLightDependence = 0.9;

/**
 * @struct FPrimarySurface
 * @brief Surface whose lighting a pixel shows: the first hit, or what a mirror or clear glass shows of the scene.
 */
struct FPrimarySurface
{
    vec3 Normal;           /**< Shading normal of that surface, facing the ray that reached it; opposite when bThrough. */
    float Distance;        /**< Length of the camera ray unfolded through mirrors and glass; 0 for the sky. */
    vec3 Albedo;           /**< Colour the lighting is divided by before filtering and multiplied by afterwards. */
    float ViewDependence;  /**< 0 when the lighting looks the same from any view, 1 when it moves with the view. */
    float LightDependence; /**< 0 when the surface scatters light evenly, 1 when it mirrors the lights' shape. */
    float GlossAlpha;      /**< GGX alpha of its sharpest reflection: the narrower, the faster it slides as the view turns. */
    bool bShowsSky;        /**< The camera ray reaches the sky, directly or through mirrors and glass. */
    bool bMirrorsSky;      /**< It reaches the sky through mirrors alone: the pixel shows that sky and nothing else. */
    bool bThrough;         /**< The surface is seen in a mirror or through glass, not directly. */
    bool bOtherFace;       /**< When bThrough, two neighbouring faces of a box differ: each shows another image of the scene. */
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
FPrimarySurface ResolvePrimarySurface (
    const FRay InRay, const FHit InHit, const FHitPoint InPoint, const FSurface InSurface, out FRay OutLastRay )
{
    OutLastRay = InRay;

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
        OutLastRay     = Ray;
        FHit Hit;
        if ( !BvhTraceClosest( Ray, Hit ) )
        {
            bShowsSky = true;
            break;
        }

        Tint *= Surface.Metallic >= 0.5 ? FresnelSchlick( max( dot( Point.ShadingNormal, -Direction ), 0.0 ), Surface.BaseColor )
                                        : Surface.BaseColor;
        Distance += Hit.Distance;
        Direction = Next;
        Point     = ResolveHitPoint( Ray, Hit );
        Surface   = LoadSurface( Point.SurfaceIndex );
    }

    /**
     * INFO: The floor a mirror shows unfolds onto the floor behind the mirror, which is lit otherwise: opposite normals keep
     *       what is seen through a surface apart from what is seen directly.
     */
    FPrimarySurface Primary;
    Primary.bThrough = IsPrimarySpecular( InSurface );
    Primary.Normal   = Primary.bThrough ? -Point.ShadingNormal : Point.ShadingNormal;
    Primary.Distance = Distance;

    const vec3 Albedo = Tint * BsdfDemodulationAlbedo( Surface, max( dot( Point.ShadingNormal, -Direction ), 0.0 ) );
    Primary.Albedo    = UnpackAlbedo( PackAlbedo( max( Albedo, vec3( BsdfMinDemodulationAlbedo ) ), 0u ) );

    /**
     * INFO: A mirror is unfolded exactly (the point behind it moves like a real one), a refraction is not: what a
     *       pixel sees through glass moves with the view whatever the surface behind it.
     */
    Primary.LightDependence = SurfaceViewDependence( Surface );
    Primary.ViewDependence  = bRefracted ? 1.0 : Primary.LightDependence;
    Primary.GlossAlpha      = SurfaceGlossAlpha( Surface );
    Primary.bShowsSky       = bShowsSky;
    Primary.bMirrorsSky     = bShowsSky && !bRefracted;
    Primary.bOtherFace      = Primary.bThrough && abs( InPoint.ShadingNormal.x ) > abs( InPoint.ShadingNormal.z );
    return Primary;
}

/* */

/**
 * @brief Whether the surface shows the lights so sharply that what it showed of a light that moved must be dropped.
 */
bool ShowsSharpLights ( const FPrimarySurface InPrimary )
{
    return InPrimary.bShowsSky || InPrimary.LightDependence >= PrimarySharpLightDependence;
}

/* */

/**
 * @brief Albedo texel of a surface, whose fourth component holds the PrimaryFlag* bits.
 */
vec4 MakeAlbedoTexel ( const FPrimarySurface InPrimary )
{
    const uint Flags =
        ( ShowsSharpLights( InPrimary ) ? PrimaryFlagSharpLights : 0u ) | ( InPrimary.bThrough ? PrimaryFlagThrough : 0u );
    return PackAlbedo( InPrimary.Albedo, Flags );
}

/* */

/**
 * @brief Finds the surface a pixel shows without tracing a path from it.
 * @param OutSky Radiance of the sky when the ray leaves the scene at once or through mirrors, black otherwise.
 */
FPrimarySurface TracePrimarySurface ( const FRay InRay, out vec3 OutSky )
{
    OutSky = vec3( 0.0 );

    FHit Hit;
    if ( BvhTraceClosest( InRay, Hit ) )
    {
        const FHitPoint Point = ResolveHitPoint( InRay, Hit );
        FRay LastRay;
        const FPrimarySurface Primary = ResolvePrimarySurface( InRay, Hit, Point, LoadSurface( Point.SurfaceIndex ), LastRay );
        if ( Primary.bMirrorsSky )
        {
            const float ConeAngle = PrimaryConeAngle() + MirrorConeAlphas * Primary.GlossAlpha;
            OutSky                = SanitizeRadiance( SkyRadiance( LastRay.Origin, LastRay.Direction, ConeAngle, 1.0 ) );
        }
        return Primary;
    }

    OutSky = SanitizeRadiance( SkyRadiance( InRay.Origin, InRay.Direction, PrimaryConeAngle(), 1.0 ) );

    FPrimarySurface Primary;
    Primary.Normal          = -InRay.Direction;
    Primary.Distance        = 0.0;
    Primary.Albedo          = vec3( 1.0 );
    Primary.ViewDependence  = 0.0;
    Primary.LightDependence = 0.0;
    Primary.GlossAlpha      = 1.0;
    Primary.bShowsSky       = true;
    Primary.bMirrorsSky     = false;
    Primary.bOtherFace      = false;
    Primary.bThrough        = false;
    return Primary;
}

#endif // LUMEN_PT_INTEGRATOR_PRIMARY_SURFACE_GLSL

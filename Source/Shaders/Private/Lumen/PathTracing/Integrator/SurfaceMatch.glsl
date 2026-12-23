/**
 * @file SurfaceMatch.glsl
 * @brief Whether a stored pixel showed the surface another pixel shows, so that they may share their lighting.
 */

#ifndef LUMEN_PT_INTEGRATOR_SURFACE_MATCH_GLSL
#define LUMEN_PT_INTEGRATOR_SURFACE_MATCH_GLSL

#include <Lumen/Geometry/Ray.glsl>

#include <Lumen/PathTracing/Integrator/Camera.glsl>
#include <Lumen/PathTracing/Integrator/PrimarySurface.glsl>
#include <Lumen/PathTracing/Storage/SurfaceGuide.glsl>

/** Smallest cosine between the normals of a pixel and of the stored pixel it reuses. */
const float MatchMinNormalCosine = 0.8;
/** Largest distance, relative to the camera distance, between a pixel's plane and the stored pixel's point. */
const float MatchPlaneTolerance = 0.01;
/** Largest distance, in pixel footprints, between a pixel's point and the stored pixel's point. */
const float MatchPointFootprints = 3.0;
/** Smallest cosine between the view and the normal counted when the footprint stretches along a grazing surface. */
const float MatchMinFootprintCosine = 0.25;
/** Largest gap along the plane, in pixel footprints stretched to the angle of the view: wider than any tap is away. */
const float MatchPlaneFootprints = 8.0;
/** Smallest cosine that stretch is bounded with. */
const float MatchMinPlaneCosine = 0.01;

/**
 * @struct FSurfaceMatch
 * @brief Surface to look for, and how far from it a stored point may lie.
 */
struct FSurfaceMatch
{
    vec3 Point;
    vec3 Normal;
    float PlaneLimit; /**< Largest distance to the tangent plane. */
    float AlongLimit; /**< Largest distance to the point for one near the plane. */
    float PointLimit; /**< Largest distance to the point, accepted instead of the plane; 0 to rely on the plane alone. */
    bool bOtherFace;  /**< FPrimarySurface.bOtherFace. */
};

/* */

/**
 * @brief Surface shown by a camera ray that met one.
 */
FSurfaceMatch MakeSurfaceMatch ( const FRay InRay, const FPrimarySurface InPrimary )
{
    const float Facing    = abs( dot( InRay.Direction, InPrimary.Normal ) );
    const float Footprint = InPrimary.Distance * PixelFootprint();

    FSurfaceMatch Match;
    Match.Point      = InRay.Origin + InRay.Direction * InPrimary.Distance;
    Match.Normal     = InPrimary.Normal;
    Match.PlaneLimit = MatchPlaneTolerance * InPrimary.Distance;
    Match.AlongLimit = MatchPlaneFootprints * Footprint / max( Facing, MatchMinPlaneCosine );
    Match.PointLimit = MatchPointFootprints * Footprint / max( Facing, MatchMinFootprintCosine );
    Match.bOtherFace = InPrimary.bOtherFace;
    return Match;
}

/* */

/**
 * @brief Whether a stored pixel showed that surface.
 * @param InGuide Guide of the stored pixel.
 * @param InCameraPosition Camera it was stored from.
 * @param InDirection Direction through the stored pixel for that camera (NeighbourDirection).
 */
bool MatchesSurface ( const FSurfaceMatch InMatch, const uint InGuide, const vec3 InCameraPosition, const vec3 InDirection )
{
    const float Depth = SurfaceGuideDepth( InGuide );
    if ( Depth <= 0.0 || ( ( InGuide & SurfaceGuideOtherFace ) != 0u ) != InMatch.bOtherFace ||
         dot( SurfaceGuideNormal( InGuide ), InMatch.Normal ) < MatchMinNormalCosine )
    {
        return false;
    }
    const vec3 Gap    = ( InCameraPosition - InMatch.Point ) + InDirection * Depth;
    const float Along = length( Gap );
    return Along <= InMatch.PointLimit ||
           ( Along <= InMatch.AlongLimit && abs( dot( Gap, InMatch.Normal ) ) <= InMatch.PlaneLimit );
}

/* */

/**
 * @brief Guide of the surface a pixel shows from the current camera.
 */
uint MakePrimaryGuide ( const FPrimarySurface InPrimary, const ivec2 InPixel )
{
    if ( InPrimary.Distance <= 0.0 )
    {
        return SurfaceGuideSky;
    }
    const vec3 Direction = CameraDepthDirection( vec2( InPixel ) + 0.5, Frame.Camera.Forward, Frame.Camera.Right );
    return PackSurfaceGuide( InPrimary.Normal, InPrimary.Distance / length( Direction ) ) |
           ( InPrimary.bOtherFace ? SurfaceGuideOtherFace : 0u );
}

#endif // LUMEN_PT_INTEGRATOR_SURFACE_MATCH_GLSL

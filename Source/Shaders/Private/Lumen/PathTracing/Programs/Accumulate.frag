/**
 * @file Accumulate.frag
 * @brief Traces one path per pixel and folds it into the history reprojected from the previous frame.
 * @details The running average keeps at most Frame.History.HistoryCount previous samples: the C++ pass lowers
 *          that bound when the lighting changes, so a moving sun or cloud layer fades its past within a few
 *          frames. Next to the radiance it keeps the second moment of the lighting (the radiance divided by
 *          the albedo of the surface the pixel shows), from which the denoiser estimates how noisy the
 *          average still is; it writes that albedo and the surface for the denoiser as well.
 */

#version 460 core

/**
 * INFO: Interface layout headers are included exactly once, here, before every path tracing
 *       library: the expander emits inclusions verbatim and ShaderCompiler reflection does not
 *       evaluate include guards, so a library must never include them itself (the driver still
 *       honours the guards, which is why function-level deduplication needs nothing else).
 */

#include <Lumen/PathTracing/Layout/FrameParams.glsl>
#include <Lumen/PathTracing/Layout/SceneBuffers.glsl>

#include <Lumen/PathTracing/Integrator/Camera.glsl>
#include <Lumen/PathTracing/Integrator/PathIntegrator.glsl>

#include <Lumen/Color/Luminance.glsl>
#include <Lumen/Geometry/Octahedral.glsl>
#include <Lumen/Random/Pcg.glsl>

layout( binding = LUMEN_PT_BINDING_HISTORY_COLOR_TEXTURE ) uniform sampler2D HistoryColor;
layout( binding = LUMEN_PT_BINDING_HISTORY_GEOMETRY_TEXTURE ) uniform sampler2D HistoryGeometry;

layout( location = LUMEN_PT_OUTPUT_COLOR ) out vec4 OutColor;
layout( location = LUMEN_PT_OUTPUT_GEOMETRY ) out vec4 OutGeometry;
layout( location = LUMEN_PT_OUTPUT_ALBEDO ) out vec4 OutAlbedo;

/** Smallest cosine between the normals of a pixel and of the history texel it reuses. */
const float HistoryMinNormalCosine = 0.8;
/** Largest distance, relative to the camera distance, between a pixel's point and the plane of the history texel. */
const float HistoryPlaneTolerance = 0.01;
/** Largest distance, relative to the camera distance, between a pixel's point and the history texel's point. */
const float HistoryPointTolerance = 0.03;
/** Below this total bilinear weight of the accepted texels, the 3x3 texels around the projection are searched. */
const float HistoryMinWeight = 0.05;
/** Fewest samples a moving camera keeps on a surface whose look follows the view (polished metal, glass). */
const float MotionMinHistory = 3.0;
/** Most samples a pixel showing the sky or a sharp reflection keeps while the light moves: enough to smooth edges. */
const float SharpLightingHistory = 3.0;
/** Brightest such a pixel's history may be, relative to its new sample, and still be kept while the light moves. */
const float SharpHistoryMaxRatio = 1.5;
/** Surfaces whose light dependence reaches this mirror the sun sharply enough to be treated like the sky. */
const float SharpLightDependence = 0.9;

/**
 * @struct FHistory
 * @brief What a pixel keeps from the previous frame.
 */
struct FHistory
{
    vec3 Color;   /**< Radiance averaged so far. */
    float Moment; /**< Average of the squared luminance of the lighting (radiance over albedo). */
    float Count;  /**< Number of samples in the averages; 0 when nothing is reused. */
};

/* */

/**
 * @brief Whether a history texel stored the same surface as this pixel's.
 */
bool IsHistoryTexelConsistent ( const vec4 InGeometry,
                                const vec2 InTexelCenter,
                                const FPrimarySurface InPrimary,
                                const vec3 InPoint )
{
    const bool bWasSky = InGeometry.z <= 0.0;
    const bool bIsSky  = InPrimary.Distance <= 0.0;
    if ( bWasSky || bIsSky )
    {
        return bWasSky && bIsSky;
    }
    if ( dot( OctahedralDecode( InGeometry.xy ), InPrimary.Normal ) < HistoryMinNormalCosine )
    {
        return false;
    }

    const vec3 PreviousPoint = PreviousCameraPoint( InTexelCenter, InGeometry.z );
    const vec3 Offset        = PreviousPoint - InPoint;
    const float Tolerance    = InPrimary.Distance;
    return abs( dot( Offset, InPrimary.Normal ) ) <= HistoryPlaneTolerance * Tolerance ||
           length( Offset ) <= HistoryPointTolerance * Tolerance;
}

/* */

/**
 * @brief History of this pixel: the same texel when the camera did not move, otherwise the bilinear blend of
 *        the texels around its projection in the previous frame that saw the same surface (or, when none of
 *        those did, the average of the 3x3 texels around it that did).
 */
FHistory FetchHistory ( const ivec2 InPixel, const FRay InRay, const FPrimarySurface InPrimary )
{
    FHistory History;
    History.Color  = vec3( 0.0 );
    History.Moment = 0.0;
    History.Count  = 0.0;
    if ( Frame.History.HistoryCount == 0u )
    {
        return History;
    }

    if ( ( Frame.History.Flags & LUMEN_PT_HISTORY_CAMERA_MOVED ) == 0u )
    {
        /**
         * INFO: A still camera sees the same surface in every pixel: the texel is reused as is. Testing it
         *       would reject the pixels on silhouettes, whose jittered ray alternates between both sides.
         */
        const vec4 Color = texelFetch( HistoryColor, InPixel, 0 );
        History.Color    = Color.rgb;
        History.Moment   = texelFetch( HistoryGeometry, InPixel, 0 ).w;
        History.Count    = Color.a;
        return History;
    }

    const bool bSky  = InPrimary.Distance <= 0.0;
    const vec3 Point = InRay.Origin + InRay.Direction * InPrimary.Distance;
    vec2 PreviousPixel;
    if ( !ProjectToPreviousCamera( bSky ? InRay.Direction : Point, bSky, PreviousPixel ) )
    {
        return History;
    }

    const vec2 Corner   = PreviousPixel - 0.5;
    const ivec2 Base    = ivec2( floor( Corner ) );
    const vec2 Fraction = Corner - vec2( Base );
    const ivec2 Extent  = ivec2( Frame.Resolve.InternalExtent );

    float TotalWeight = 0.0;
    for ( int Tap = 0; Tap < 4; Tap++ )
    {
        const ivec2 Offset = ivec2( Tap & 1, Tap >> 1 );
        const ivec2 Texel  = Base + Offset;
        if ( any( lessThan( Texel, ivec2( 0 ) ) ) || any( greaterThanEqual( Texel, Extent ) ) )
        {
            continue;
        }

        const vec4 Geometry = texelFetch( HistoryGeometry, Texel, 0 );
        if ( !IsHistoryTexelConsistent( Geometry, vec2( Texel ) + 0.5, InPrimary, Point ) )
        {
            continue;
        }

        const vec2 Bilinear = mix( vec2( 1.0 ) - Fraction, Fraction, vec2( Offset ) );
        const float Weight  = Bilinear.x * Bilinear.y;
        const vec4 Color    = texelFetch( HistoryColor, Texel, 0 );
        History.Color += Color.rgb * Weight;
        History.Moment += Geometry.w * Weight;
        History.Count += Color.a * Weight;
        TotalWeight += Weight;
    }

    if ( TotalWeight < HistoryMinWeight )
    {
        /**
         * INFO: The bilinear footprint straddles a silhouette that moved: a pixel just outside it still finds its
         *       surface a texel further. Without this search every silhouette pixel restarts from one sample on
         *       every frame of a camera move and shows as a speckled outline.
         */
        History.Color       = vec3( 0.0 );
        History.Moment      = 0.0;
        History.Count       = 0.0;
        TotalWeight         = 0.0;
        const ivec2 Nearest = ivec2( floor( PreviousPixel ) );
        for ( int Tap = 0; Tap < 9; Tap++ )
        {
            const ivec2 Texel = Nearest + ivec2( Tap % 3 - 1, Tap / 3 - 1 );
            if ( any( lessThan( Texel, ivec2( 0 ) ) ) || any( greaterThanEqual( Texel, Extent ) ) )
            {
                continue;
            }

            const vec4 Geometry = texelFetch( HistoryGeometry, Texel, 0 );
            if ( !IsHistoryTexelConsistent( Geometry, vec2( Texel ) + 0.5, InPrimary, Point ) )
            {
                continue;
            }

            const vec4 Color = texelFetch( HistoryColor, Texel, 0 );
            History.Color += Color.rgb;
            History.Moment += Geometry.w;
            History.Count += Color.a;
            TotalWeight += 1.0;
        }
        if ( TotalWeight == 0.0 )
        {
            return History;
        }
    }

    History.Color /= TotalWeight;
    History.Moment /= TotalWeight;
    History.Count = floor( History.Count / TotalWeight );
    return History;
}

/* */

void main ()
{
    const ivec2 Pixel = ivec2( gl_FragCoord.xy );

    FRng Rng = RngCreate( uvec3( Pixel, Frame.Integrator.SampleIndex ) );

    const vec2 Jitter = RngNextFloat2( Rng );
    const FRay Ray    = GeneratePrimaryRay( vec2( Pixel ) + Jitter );

    FPrimarySurface Primary;
    const vec3 Sample      = PathTraceRadiance( Ray, Rng, Primary );
    const float SampleLuma = Luminance( Sample / Primary.Albedo );
    const FHistory History = FetchHistory( Pixel, Ray, Primary );

    /**
     * INFO: Incremental mean: stays accurate over thousands of samples unlike ( sum + x ) / ( n + 1 ).
     */
    float MaxHistory = float( Frame.History.HistoryCount );
    if ( ( Frame.History.Flags & LUMEN_PT_HISTORY_CAMERA_MOVED ) != 0u )
    {
        /**
         * INFO: A reflection slides over its surface when the camera moves: reprojected like the surface, its history
         *       trails behind. The sharper the reflection, the shorter the history it keeps while the camera moves.
         */
        MaxHistory = min( MaxHistory, max( MotionMinHistory, MaxHistory * Square( 1.0 - Primary.ViewDependence ) ) );
    }
    if ( ( Frame.History.Flags & LUMEN_PT_HISTORY_LIGHTING_CHANGED ) != 0u )
    {
        /**
         * INFO: The sun is thousands of times brighter than white: kept at even a tenth of its weight, its previous
         *       position still saturates the display and the sun leaves a trail of discs, in the sky and in what
         *       reflects it. The sky is analytic and noiseless, a sharp reflection nearly so: their history keeps a
         *       few samples to smooth edges, and is dropped when it is much brighter than the new sample, so the sun
         *       leaves nothing where it was. A glossy surface keeps as little history as its look depends on the
         *       direction of the light.
         */
        if ( Primary.bShowsSky || Primary.LightDependence >= SharpLightDependence )
        {
            MaxHistory = min( MaxHistory, SharpLightingHistory );
            if ( Luminance( History.Color ) > SharpHistoryMaxRatio * Luminance( Sample ) )
            {
                MaxHistory = 0.0;
            }
        }
        else
        {
            MaxHistory = min( MaxHistory, floor( MaxHistory * Square( 1.0 - Primary.LightDependence ) ) );
        }
    }
    const float Count = min( History.Count, MaxHistory ) + 1.0;
    const float Blend = 1.0 / Count;

    OutColor = vec4( mix( History.Color, Sample, Blend ), Count );
    OutGeometry =
        vec4( OctahedralEncode( Primary.Normal ), Primary.Distance, mix( History.Moment, SampleLuma * SampleLuma, Blend ) );
    OutAlbedo = vec4( Primary.Albedo, 1.0 );
}

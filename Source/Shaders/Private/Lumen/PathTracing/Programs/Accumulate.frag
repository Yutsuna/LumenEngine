/**
 * @file Accumulate.frag
 * @brief Traces one path per pixel and folds it into the history reprojected from the previous frame.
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
layout( binding = LUMEN_PT_BINDING_HISTORY_FAST_TEXTURE ) uniform sampler2D HistoryFast;

layout( location = LUMEN_PT_OUTPUT_COLOR ) out vec4 OutColor;
layout( location = LUMEN_PT_OUTPUT_GEOMETRY ) out vec4 OutGeometry;
layout( location = LUMEN_PT_OUTPUT_ALBEDO ) out vec4 OutAlbedo;
layout( location = LUMEN_PT_OUTPUT_FAST ) out vec4 OutFast;

/** Smallest cosine between the normals of a pixel and of the history texel it reuses. */
const float HistoryMinNormalCosine = 0.8;
/** Largest distance, relative to the camera distance, between a pixel's point and the plane of the history texel. */
const float HistoryPlaneTolerance = 0.01;
/** Largest distance, in pixel footprints, between a pixel's point and the history texel's point. */
const float HistoryPointFootprints = 3.0;
/** Smallest cosine between the view and the normal counted when the footprint stretches along a grazing surface. */
const float HistoryMinFootprintCosine = 0.25;
/** Below this total bilinear weight of the accepted texels, the 3x3 texels around the projection are searched. */
const float HistoryMinWeight = 0.05;
/** Fewest samples a moving camera keeps on a surface whose look follows the view (polished metal, glass). */
const float MotionMinHistory = 3.0;
/** Largest turn of the view (radians), relative to the alpha of a surface's sharpest reflection, its history may span. */
const float MotionMaxGlossTurn = 0.5;
/** Smallest turn of the view per frame that is counted, so that a still direction never divides by zero. */
const float MotionMinViewTurn = 1.0e-4;
/** Most samples a pixel showing the sky or a sharp reflection keeps while the light moves: enough to smooth edges. */
const float SharpLightingHistory = 3.0;
/** Brightest such a pixel's history may be, relative to its new sample, and still be kept while the light moves. */
const float SharpHistoryMaxRatio = 1.5;
/** Surfaces whose light dependence reaches this mirror the sun sharply enough to be treated like the sky. */
const float SharpLightDependence = 0.9;
/** Most samples a moving camera keeps from history that blends several surfaces (texels on a silhouette). */
const float MixedHistoryMax = 1.0;
/** Purity from which a short average is trusted to bound its neighbours: below, it blends another surface. */
const float PureHistoryMin = 0.9;
/** Most samples the short average keeps: the longest a change of the scene may linger in the long average. */
const float FastHistoryMax = 4.0;
/** Half-width of the clamping range, in standard deviations of the neighbouring short averages. */
const float RectifySigmaScale = 1.5;
/** Smallest half-width of the clamping range, relative to the mean: keeps a noiseless region from being pinched. */
const float RectifyMinRelativeSigma = 0.02;
/** Clamping shift, relative to the half-width of the range, beyond which the long average restarts short. */
const float RectifyRestartShift = 0.25;

/**
 * @struct FHistory
 * @brief What a pixel keeps from the previous frame.
 */
struct FHistory
{
    vec3 Color;   /**< Radiance averaged so far. */
    float Moment; /**< Average of the squared luminance of the lighting (radiance over albedo). */
    float Count;  /**< Number of samples in the averages; 0 when nothing is reused. */
    vec3 Fast;    /**< Radiance averaged over the last FastHistoryMax samples at most. */
    float Purity; /**< Share of the averages that comes from the surface the history texels store: 1 off silhouettes. */
};

/* */

/**
 * @struct FHistoryRange
 * @brief Radiance the neighbourhood of a pixel showed over the last few frames: the long average is held inside.
 */
struct FHistoryRange
{
    vec3 Min;
    vec3 Max;
    bool bValid; /**< At least one neighbouring texel saw the same surface. */
};

/* */

/**
 * @brief Whether a history texel stored the same surface as this pixel's.
 * @details The point test bounds the gap in pixel footprints, not in a fraction of the camera distance: a few
 *          percent of that distance spans tens of pixels, within which a pixel just revealed beside an object
 *          finds the object's own surface where it faces the same way (the top of an emitter above the floor)
 *          and inherits its radiance, which the camera then drags as a bright arc.
 */
bool IsHistoryTexelConsistent (
    const vec4 InGeometry, const vec2 InTexelCenter, const FPrimarySurface InPrimary, const FRay InRay, const vec3 InPoint )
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
    const float Footprint    = InPrimary.Distance * 2.0 * Frame.Camera.TanHalfFovY / Frame.Resolve.InternalExtent.y;
    const float Facing       = max( abs( dot( InRay.Direction, InPrimary.Normal ) ), HistoryMinFootprintCosine );
    return abs( dot( Offset, InPrimary.Normal ) ) <= HistoryPlaneTolerance * InPrimary.Distance ||
           length( Offset ) <= HistoryPointFootprints * Footprint / Facing;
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
    History.Fast   = vec3( 0.0 );
    History.Purity = 1.0;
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
        const vec4 Color    = texelFetch( HistoryColor, InPixel, 0 );
        const vec4 Geometry = texelFetch( HistoryGeometry, InPixel, 0 );
        const vec4 Fast     = texelFetch( HistoryFast, InPixel, 0 );
        const vec3 Point    = InRay.Origin + InRay.Direction * InPrimary.Distance;
        const bool bSame    = IsHistoryTexelConsistent( Geometry, vec2( InPixel ) + 0.5, InPrimary, InRay, Point );
        History.Color       = Color.rgb;
        History.Moment      = Geometry.w;
        History.Count       = Color.a;
        History.Fast        = Fast.rgb;
        History.Purity      = bSame ? Fast.a : 0.0;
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
    float Purity      = 0.0;
    for ( int Tap = 0; Tap < 4; Tap++ )
    {
        const ivec2 Offset = ivec2( Tap & 1, Tap >> 1 );
        const ivec2 Texel  = Base + Offset;
        if ( any( lessThan( Texel, ivec2( 0 ) ) ) || any( greaterThanEqual( Texel, Extent ) ) )
        {
            continue;
        }

        const vec4 Geometry = texelFetch( HistoryGeometry, Texel, 0 );
        if ( !IsHistoryTexelConsistent( Geometry, vec2( Texel ) + 0.5, InPrimary, InRay, Point ) )
        {
            continue;
        }

        const vec2 Bilinear = mix( vec2( 1.0 ) - Fraction, Fraction, vec2( Offset ) );
        const float Weight  = Bilinear.x * Bilinear.y;
        const vec4 Color    = texelFetch( HistoryColor, Texel, 0 );
        History.Color += Color.rgb * Weight;
        History.Moment += Geometry.w * Weight;
        History.Count += Color.a * Weight;
        const vec4 Fast = texelFetch( HistoryFast, Texel, 0 );
        History.Fast += Fast.rgb * Weight;
        Purity += Fast.a * Weight;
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
        History.Fast        = vec3( 0.0 );
        TotalWeight         = 0.0;
        Purity              = 0.0;
        const ivec2 Nearest = ivec2( floor( PreviousPixel ) );
        for ( int Tap = 0; Tap < 9; Tap++ )
        {
            const ivec2 Texel = Nearest + ivec2( Tap % 3 - 1, Tap / 3 - 1 );
            if ( any( lessThan( Texel, ivec2( 0 ) ) ) || any( greaterThanEqual( Texel, Extent ) ) )
            {
                continue;
            }

            const vec4 Geometry = texelFetch( HistoryGeometry, Texel, 0 );
            if ( !IsHistoryTexelConsistent( Geometry, vec2( Texel ) + 0.5, InPrimary, InRay, Point ) )
            {
                continue;
            }

            const vec4 Color = texelFetch( HistoryColor, Texel, 0 );
            History.Color += Color.rgb;
            History.Moment += Geometry.w;
            History.Count += Color.a;
            const vec4 Fast = texelFetch( HistoryFast, Texel, 0 );
            History.Fast += Fast.rgb;
            Purity += Fast.a;
            TotalWeight += 1.0;
        }
        if ( TotalWeight == 0.0 )
        {
            return History;
        }
    }

    History.Color /= TotalWeight;
    History.Moment /= TotalWeight;
    History.Fast /= TotalWeight;
    History.Purity = Purity / TotalWeight;
    History.Count  = floor( History.Count / TotalWeight );
    return History;
}

/* */

/**
 * @brief Range of the short averages of the 3x3 texels, around where the previous frame saw this pixel's point,
 *        that saw the same surface: their mean plus or minus RectifySigmaScale of their standard deviation.
 * @details The short averages hold a few samples each: their spread across the neighbourhood measures the noise
 *          the long average may legitimately differ by, and what the scene really changed lies far outside it.
 */
FHistoryRange GatherHistoryRange ( const ivec2 InPixel, const FRay InRay, const FPrimarySurface InPrimary )
{
    FHistoryRange Range;
    Range.Min    = vec3( 0.0 );
    Range.Max    = vec3( 0.0 );
    Range.bValid = false;

    const bool bSky    = InPrimary.Distance <= 0.0;
    const vec3 Point   = InRay.Origin + InRay.Direction * InPrimary.Distance;
    vec2 PreviousPixel = vec2( InPixel ) + 0.5;
    if ( ( Frame.History.Flags & LUMEN_PT_HISTORY_CAMERA_MOVED ) != 0u &&
         !ProjectToPreviousCamera( bSky ? InRay.Direction : Point, bSky, PreviousPixel ) )
    {
        return Range;
    }

    const ivec2 Nearest = ivec2( floor( PreviousPixel ) );
    const ivec2 Extent  = ivec2( Frame.Resolve.InternalExtent );
    vec3 Sum            = vec3( 0.0 );
    vec3 SquareSum      = vec3( 0.0 );
    float TexelCount    = 0.0;
    for ( int Tap = 0; Tap < 9; Tap++ )
    {
        const ivec2 Texel = Nearest + ivec2( Tap % 3 - 1, Tap / 3 - 1 );
        if ( any( lessThan( Texel, ivec2( 0 ) ) ) || any( greaterThanEqual( Texel, Extent ) ) )
        {
            continue;
        }
        if ( !IsHistoryTexelConsistent( texelFetch( HistoryGeometry, Texel, 0 ), vec2( Texel ) + 0.5, InPrimary, InRay, Point ) )
        {
            continue;
        }

        const vec4 Fast = texelFetch( HistoryFast, Texel, 0 );
        if ( Fast.a < PureHistoryMin )
        {
            continue;
        }
        Sum += Fast.rgb;
        SquareSum += Fast.rgb * Fast.rgb;
        TexelCount += 1.0;
    }
    if ( TexelCount == 0.0 )
    {
        return Range;
    }

    const vec3 Mean  = Sum / TexelCount;
    const vec3 Sigma = max( sqrt( max( SquareSum / TexelCount - Mean * Mean, vec3( 0.0 ) ) ),
                            RectifyMinRelativeSigma * Mean + vec3( LUMEN_MIN_DIVISOR ) );
    Range.Min        = max( Mean - RectifySigmaScale * Sigma, vec3( 0.0 ) );
    Range.Max        = Mean + RectifySigmaScale * Sigma;
    Range.bValid     = true;
    return Range;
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
    FHistory History       = FetchHistory( Pixel, Ray, Primary );

    /**
     * INFO: Incremental mean: stays accurate over thousands of samples unlike ( sum + x ) / ( n + 1 ).
     */
    float MaxHistory = float( Frame.History.HistoryCount );

    /**
     * INFO: A still scene keeps its long average untouched: it converges to the exact mean, which clamping
     *       to a noisy reference would bias (a caustic is a few bright samples among many dark ones). Once the
     *       view or the lighting changed, the long average may hold what the scene no longer shows: it is held
     *       within the range of the recent samples around it, and restarts short when that moved it noticeably,
     *       so the new look converges as fast as the short average did.
     */
    if ( History.Count > 0.0 && Frame.History.Flags != 0u )
    {
        const FHistoryRange Range = GatherHistoryRange( Pixel, Ray, Primary );
        if ( Range.bValid )
        {
            const vec3 Rectified  = clamp( History.Color, Range.Min, Range.Max );
            const float Shift     = Luminance( abs( Rectified - History.Color ) );
            const float HalfWidth = 0.5 * Luminance( Range.Max - Range.Min );
            if ( Shift > RectifyRestartShift * HalfWidth )
            {
                MaxHistory = min( MaxHistory, FastHistoryMax );
            }
            const float RectifiedLuma = Luminance( Rectified / Primary.Albedo );
            History.Color             = Rectified;
            History.Moment            = max( History.Moment, RectifiedLuma * RectifiedLuma );
        }
    }

    if ( ( Frame.History.Flags & LUMEN_PT_HISTORY_CAMERA_MOVED ) != 0u )
    {
        /**
         * INFO: A reflection slides over its surface when the camera moves: reprojected like the surface, its history
         *       trails behind. The sharper the reflection, the shorter the history it keeps while the camera moves.
         */
        MaxHistory = min( MaxHistory, max( MotionMinHistory, MaxHistory * Square( 1.0 - Primary.ViewDependence ) ) );

        /**
         * INFO: A still camera keeps averaging the texels on a silhouette, whose jittered rays fall on either side:
         *       their average blends both surfaces (an emitter and the floor behind it) while their geometry only
         *       stores the last one. Once the camera moves, a pixel of the floor reprojected there would inherit
         *       the emitter at the weight of a full history and stamp its rim on the floor, where it then fades
         *       over seconds. A blended history is kept only in proportion to its purity: enough to smooth the
         *       silhouette, too little to leave anything behind.
         */
        MaxHistory = min( MaxHistory, floor( mix( MixedHistoryMax, MaxHistory, History.Purity ) ) );

        /**
         * INFO: Every surface also reflects through a glossy lobe (even a rough floor shows a highlight under an
         *       emitter, and a sheen of the sky at grazing angles): that part of its look slides as the direction
         *       from which the point is seen turns. A bound in frames alone lets a fast camera turn that direction
         *       by tens of degrees within the history, which then holds highlights and sheen seen from far away
         *       views: they are left behind as marks, and fade only over seconds once the camera stops. The
         *       history keeps instead as many frames as fit in a turn proportional to the lobe width.
         */
        if ( Primary.Distance > 0.0 )
        {
            const vec3 Point        = Ray.Origin + Ray.Direction * Primary.Distance;
            const vec3 PreviousView = normalize( Point - Frame.History.PreviousPosition );
            const float ViewTurn    = max( length( PreviousView - Ray.Direction ), MotionMinViewTurn );
            const float GlossFrames = floor( MotionMaxGlossTurn * Primary.GlossAlpha / ViewTurn );
            MaxHistory              = min( MaxHistory, max( MotionMinHistory, GlossFrames ) );
        }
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

    /**
     * INFO: The new sample is of this pixel's surface: it dilutes whatever share of the history came from another.
     */
    const float FastCount = min( Count, FastHistoryMax );
    const float Purity    = Count > 1.0 ? mix( History.Purity, 1.0, Blend ) : 1.0;
    OutFast               = vec4( mix( History.Fast, Sample, 1.0 / FastCount ), Purity );
}

/**
 * @file Wavelet.glsl
 * @brief One pass of the edge-avoiding wavelet filter, over a window of pixels the group loads once and shares.
 */

#ifndef LUMEN_PT_DENOISE_WAVELET_GLSL
#define LUMEN_PT_DENOISE_WAVELET_GLSL

#include <Lumen/Color/Luminance.glsl>
#include <Lumen/Core/Constants.glsl>
#include <Lumen/Core/Math.glsl>

#include <Lumen/PathTracing/Denoise/SurfaceWeight.glsl>
#include <Lumen/PathTracing/Integrator/Camera.glsl>
#include <Lumen/PathTracing/Storage/ShownLighting.glsl>
#include <Lumen/PathTracing/Storage/SurfaceGuide.glsl>

/** Constants */

/** Side in texels of the block of the window a group filters (consumed by the stage, not here). */
const int WaveletBlockSide = 16;
/** Distance from a tap to the centre's tangent plane, in pixel footprints, dividing its weight by e. */
const float WaveletPlaneFootprints = 4.0;
/** Floor of the luminance tolerance, so that a converged pixel still blends with identical neighbours. */
const float WaveletMinLuminanceTolerance = 1.0e-4;
/** Smallest weight of a texel that counts as a neighbour on the same surface when measuring the noise. */
const float SpreadMinWeight = 0.05;
/** Weights of a tap along one axis: at the centre, and one step away. */
const float WaveletCenterWeight = 0.5;
const float WaveletSideWeight   = 0.25;
/** Sentinel for "no tap has contributed yet" (a luminance is always non-negative). */
const float WaveletNoLuminance = -1.0;

/** Shared window loaded once per group before filtering */

/** Lighting of the window, as four half floats. */
shared uvec2 WindowLighting[LUMEN_PT_WAVELET_MAX_WINDOW_SIDE * LUMEN_PT_WAVELET_MAX_WINDOW_SIDE];
/** Surface of the window: normal, and depth along the camera axis (0 for the sky). */
shared vec4 WindowSurface[LUMEN_PT_WAVELET_MAX_WINDOW_SIDE * LUMEN_PT_WAVELET_MAX_WINDOW_SIDE];

/** Pass geometry */

/**
 * @struct FWaveletPass
 * @brief Geometry of a pass inside its window.
 */
struct FWaveletPass
{
    int WindowSide;     /**< Texels in a row of the window. */
    int Spacing;        /**< Texels of the window between two taps. */
    int Pitch;          /**< Pixels between two neighbouring texels of the window. */
    int VarianceRadius; /**< Radius in texels of the area the noise of a young pixel is measured over; 0 for none. */
};

/** Tangent plane of the filtered pixel */

/**
 * @struct FTangentPlane
 * @brief Distances to the tangent plane of the filtered pixel, in tolerances, as functions of a tap's position.
 * @details A tap at depth D along the direction through its pixel lies at D * Slope - Offset from the plane, where
 *          Slope is linear in the pixel offset: no position has to be rebuilt for each tap.
 */
struct FTangentPlane
{
    float Slope;
    float SlopeX;
    float SlopeY;
    float Offset;
};

/** Window load and store */

/**
 * @brief Stores one texel of the window; every invocation of the group loads its share before the barrier.
 */
void StoreWindowTexel ( const int InIndex, const vec4 InLighting, const uint InGuide )
{
    WindowLighting[InIndex] = uvec2( packHalf2x16( InLighting.rg ), packHalf2x16( InLighting.ba ) );
    WindowSurface[InIndex]  = vec4( SurfaceGuideNormal( InGuide ), SurfaceGuideDepth( InGuide ) );
}

vec4 LoadWindowLighting ( const int InIndex )
{
    return vec4( unpackHalf2x16( WindowLighting[InIndex].x ), unpackHalf2x16( WindowLighting[InIndex].y ) );
}

/** Tangent plane helpers */

/**
 * @brief Tangent plane of the surface a pixel shows.
 */
FTangentPlane MakeTangentPlane ( const ivec2 InPixel, const vec4 InSurface )
{
    const FPixelDirections Directions = MakePixelDirections( InPixel, Frame.Camera.Forward, Frame.Camera.Right );
    const float Distance              = InSurface.w * length( Directions.Center );
    const float InverseTolerance      = 1.0 / ( WaveletPlaneFootprints * PixelFootprint() * Distance );

    FTangentPlane Plane;
    Plane.Slope  = dot( InSurface.xyz, Directions.Center ) * InverseTolerance;
    Plane.SlopeX = dot( InSurface.xyz, Directions.StepX ) * InverseTolerance;
    Plane.SlopeY = dot( InSurface.xyz, Directions.StepY ) * InverseTolerance;
    Plane.Offset = Plane.Slope * InSurface.w;
    return Plane;
}

/**
 * @brief Distance to the plane, in tolerances, of the point InOffset pixels away at the given depth.
 */
float TangentPlaneDistance ( const FTangentPlane InPlane, const vec2 InOffset, const float InDepth )
{
    return abs( ( InPlane.Slope + InPlane.SlopeX * InOffset.x + InPlane.SlopeY * InOffset.y ) * InDepth - InPlane.Offset );
}

/** Spatial noise estimate */

/**
 * @struct FLuminanceSpread
 * @brief Lighting luminance around a pixel.
 */
struct FLuminanceSpread
{
    float Variance;
    float Highest; /**< Largest luminance around the pixel, itself excluded; negative when no neighbour shows its surface. */
};

/**
 * @brief Spread of the lighting luminance across the texels around a pixel that show its surface.
 */
FLuminanceSpread
EstimateSpatialSpread ( const FWaveletPass InPass, const FTangentPlane InPlane, const int InCenter, const vec3 InNormal )
{
    FLuminanceSpread Spread;
    Spread.Variance = 0.0;
    Spread.Highest  = WaveletNoLuminance;

    /**
     * INFO: Weighted moments of luminance over the window. The brightest tap is tracked
     *       separately so it can be subtracted from the moments afterwards (see below).
     */
    float TotalWeight        = 0.0;
    float Mean               = 0.0;
    float SquareMean         = 0.0;
    float BrightestLuminance = WaveletNoLuminance;
    float BrightestWeight    = 0.0;
    for ( int OffsetY = -InPass.VarianceRadius; OffsetY <= InPass.VarianceRadius; OffsetY++ )
    {
        for ( int OffsetX = -InPass.VarianceRadius; OffsetX <= InPass.VarianceRadius; OffsetX++ )
        {
            const int Index     = InCenter + OffsetY * InPass.WindowSide + OffsetX;
            const vec4 Lighting = LoadWindowLighting( Index );
            const vec4 Surface  = WindowSurface[Index];
            if ( Surface.w <= 0.0 || !HasLighting( Lighting ) )
            {
                continue;
            }
            const vec2 Offset        = vec2( OffsetX, OffsetY ) * float( InPass.Pitch );
            const float PlaneWeight  = exp( -TangentPlaneDistance( InPlane, Offset, Surface.w ) );
            const float Weight       = NormalWeight( InNormal, Surface.xyz ) * PlaneWeight;
            const float TapLuminance = Luminance( Lighting.rgb );
            TotalWeight += Weight;
            Mean += Weight * TapLuminance;
            SquareMean += Weight * TapLuminance * TapLuminance;

            /**
             * INFO: Brightest is tracked over all taps, centre included: we want the
             *       variance of the surface without the outlier.
             */

             if ( Weight > SpreadMinWeight && TapLuminance > BrightestLuminance )
            {
                BrightestLuminance = TapLuminance;
                BrightestWeight    = Weight;
            }

            /**
             * INFO: Highest excludes the centre: the caller clamps the centre itself
             *       against it, which would be a no-op if the centre were included.
             */

            if ( Weight > SpreadMinWeight && Index != InCenter )
            {
                Spread.Highest = max( Spread.Highest, TapLuminance );
            }
        }
    }

    /**
     * INFO: Remove the brightest tap from the moments. Its weight is still part of
     *       TotalWeight, so subtract it first, then renormalise both moments.
     */

    TotalWeight -= BrightestWeight;
    if ( TotalWeight <= SpreadMinWeight )
    {
        return Spread;
    }
    Mean            = ( Mean - BrightestWeight * BrightestLuminance ) / TotalWeight;
    SquareMean      = ( SquareMean - BrightestWeight * BrightestLuminance * BrightestLuminance ) / TotalWeight;
    Spread.Variance = max( SquareMean - Mean * Mean, 0.0 );
    return Spread;
}

/** Filter pass */

/**
 * @brief Filters one pixel of the window.
 * @param InPixel Pixel of the image the texel InCenter of the window holds.
 * @return Texel to store: filtered lighting in rgb, standard deviation in a (see ShownLighting.glsl).
 */
vec4 FilterWavelet ( const FWaveletPass InPass, const ivec2 InPixel, const int InCenter )
{
    vec4 Center        = LoadWindowLighting( InCenter );
    const vec4 Surface = WindowSurface[InCenter];
    if ( Surface.w <= 0.0 )
    {
        return Center;
    }

    /**
     * INFO: A negative deviation marks a pixel too young to measure its noise over time: the spread of the luminance
     *       across its own surface stands in for it, on the first pass only.
     */

    const FTangentPlane Plane = MakeTangentPlane( InPixel, Surface );
    const bool bEmpty         = !HasLighting( Center );
    float CenterVariance      = bEmpty ? 0.0 : Square( Center.a );
    if ( InPass.VarianceRadius > 0 && Center.a < 0.0 && !bEmpty )
    {
        const FLuminanceSpread Spread = EstimateSpatialSpread( InPass, Plane, InCenter, Surface.xyz );
        CenterVariance                = max( CenterVariance, Spread.Variance );

        /**
         * INFO: Clamp the centre to the brightest neighbour: a single lucky path
         *       that found an emitter would otherwise keep its brightness through
         *       the whole pass.
         */

        const float Brightness = Luminance( Center.rgb );
        if ( Spread.Highest >= 0.0 && Brightness > Spread.Highest )
        {
            Center.rgb *= Spread.Highest / Brightness;
        }
    }

    /**
     * INFO: A pixel without lighting takes that of its neighbours, whatever their luminance.
     */

    const float CenterLuminance = Luminance( Center.rgb );
    const float InverseTolerance =
        bEmpty ? 0.0 : 1.0 / ( Frame.Denoise.LuminanceSigma * sqrt( CenterVariance ) + WaveletMinLuminanceTolerance );

    /**
     * INFO: Seed with the centre so the loop below only handles the 8 neighbours.
     */

    float TotalWeight = bEmpty ? 0.0 : WaveletCenterWeight * WaveletCenterWeight;
    vec3 Lighting     = bEmpty ? vec3( 0.0 ) : Center.rgb * TotalWeight;
    float Variance    = CenterVariance * TotalWeight * TotalWeight;
    for ( int OffsetY = -1; OffsetY <= 1; OffsetY++ )
    {
        for ( int OffsetX = -1; OffsetX <= 1; OffsetX++ )
        {
            if ( OffsetX == 0 && OffsetY == 0 )
            {
                continue;
            }
            const int Index        = InCenter + ( OffsetY * InPass.WindowSide + OffsetX ) * InPass.Spacing;
            const vec4 Tap         = LoadWindowLighting( Index );
            const vec4 TapSurface  = WindowSurface[Index];
            const vec2 Offset      = vec2( OffsetX, OffsetY ) * float( InPass.Spacing * InPass.Pitch );
            const float Kernel     = ( OffsetX == 0 ? WaveletCenterWeight : WaveletSideWeight ) *
                                     ( OffsetY == 0 ? WaveletCenterWeight : WaveletSideWeight );
            const float Difference = TangentPlaneDistance( Plane, Offset, TapSurface.w ) +
                                     abs( Luminance( Tap.rgb ) - CenterLuminance ) * InverseTolerance;
            const bool bUsable     = TapSurface.w > 0.0 && HasLighting( Tap );
            const float Weight     = bUsable ? Kernel * NormalWeight( Surface.xyz, TapSurface.xyz ) * exp( -Difference ) : 0.0;
            Lighting += Tap.rgb * Weight;
            Variance += Square( Tap.a * Weight );
            TotalWeight += Weight;
        }
    }

    if ( TotalWeight <= LUMEN_MIN_DIVISOR )
    {
        return vec4( Center.rgb, bEmpty ? LightingEmpty : sqrt( CenterVariance ) );
    }
    return vec4( Lighting / TotalWeight, sqrt( Variance ) / TotalWeight );
}

#endif // LUMEN_PT_DENOISE_WAVELET_GLSL

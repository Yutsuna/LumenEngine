/**
 * @file Resolve.frag
 * @brief Post stage: the wavelet passes of the denoiser, then the displayable image (exposure, tone mapping, sRGB).
 * @details Frame.Denoise.Pass selects what one draw does:
 *          - the wavelet passes filter the lighting (the radiance divided by the albedo) with an edge-avoiding
 *            a-trous kernel whose taps spread by Frame.Denoise.StepWidth (Dammertz 2010; Schied 2017). Taps are
 *            weighted by how alike their surfaces are (normal and plane) and by how much their lighting differs
 *            compared with the noise the history still holds: a pixel that has averaged many samples is barely
 *            filtered, a pixel that has just been revealed is filtered broadly. The variance travels with the
 *            lighting from pass to pass, filtered with the squared weights, and is stored as a standard
 *            deviation so that the half-float targets neither overflow nor flush it to zero;
 *          - the resolve passes multiply the lighting back by the albedo (or read the plain average when
 *            denoising is off), then apply exposure, the ACES curve, the sRGB transfer and a dither.
 */

#version 460 core

#include <Lumen/Color/Luminance.glsl>
#include <Lumen/Color/Srgb.glsl>
#include <Lumen/Color/Tonemap.glsl>
#include <Lumen/Core/Math.glsl>
#include <Lumen/Geometry/Octahedral.glsl>
#include <Lumen/Random/Pcg.glsl>

#include <Lumen/PathTracing/Layout/FrameParams.glsl>

#include <Lumen/PathTracing/Integrator/Camera.glsl>

layout( binding = LUMEN_PT_BINDING_FILTER_INPUT_TEXTURE ) uniform sampler2D FilterInput;
layout( binding = LUMEN_PT_BINDING_GEOMETRY_TEXTURE ) uniform sampler2D Geometry;
layout( binding = LUMEN_PT_BINDING_ALBEDO_TEXTURE ) uniform sampler2D Albedo;

layout( location = 0 ) out vec4 OutColor;

/** Sharpness of the normal weight: cos^power between the normals of two taps. */
const float DenoiseNormalPower = 32.0;
/** Distance from a tap to the centre's tangent plane, relative to the camera distance, dividing its weight by e. */
const float DenoisePlaneTolerance = 0.02;
/** Floor of the luminance tolerance, so that a converged pixel still blends with identical neighbours. */
const float DenoiseMinLuminanceTolerance = 1.0e-4;
/** Below this many accumulated samples the variance is measured across neighbours instead of over time. */
const float DenoiseSpatialVarianceHistory = 4.0;
/** Number of taps of the 3x3 kernel. */
const int DenoiseTapCount = 9;
/** Largest lighting written to the half-float filter targets (the half-float maximum is 65504). */
const float DenoiseMaxStoredLighting = 65000.0;

/**
 * @struct FFilterTap
 * @brief Lighting, its variance and the surface of one texel.
 */
struct FFilterTap
{
    vec3 Lighting;
    float Variance;
    vec3 Normal;
    float Distance; /**< 0 for the sky. */
    float Count;    /**< Samples accumulated (first pass only). */
};

/* */

/**
 * @brief Reads a texel of the filter input: the temporal accumulation for the first pass, the previous pass
 *        afterwards.
 */
FFilterTap LoadFilterTap ( const ivec2 InTexel )
{
    const vec4 Input        = texelFetch( FilterInput, InTexel, 0 );
    const vec4 TexelSurface = texelFetch( Geometry, InTexel, 0 );

    FFilterTap Tap;
    Tap.Normal   = OctahedralDecode( TexelSurface.xy );
    Tap.Distance = TexelSurface.z;
    Tap.Count    = 1.0;
    if ( Frame.Denoise.Pass == LUMEN_PT_PASS_FIRST_WAVELET )
    {
        Tap.Lighting     = Input.rgb / max( texelFetch( Albedo, InTexel, 0 ).rgb, vec3( LUMEN_MIN_DIVISOR ) );
        Tap.Count        = max( Input.a, 1.0 );
        const float Mean = Luminance( Tap.Lighting );
        Tap.Variance     = max( TexelSurface.w - Mean * Mean, 0.0 ) / Tap.Count;
    }
    else
    {
        Tap.Lighting = Input.rgb;
        Tap.Variance = Input.a * Input.a;
    }
    if ( !IsFinite( Tap.Lighting ) || !IsFinite( Tap.Variance ) )
    {
        Tap.Lighting = vec3( 0.0 );
        Tap.Variance = 0.0;
    }
    return Tap;
}

/* */

/**
 * @brief World position a texel shows: its camera ray at the stored distance.
 */
vec3 TapPosition ( const ivec2 InTexel, const float InDistance )
{
    return Frame.Camera.Position +
           CameraDirectionThrough( vec2( InTexel ) + 0.5, Frame.Camera.Forward, Frame.Camera.Right ) * InDistance;
}

/* */

/**
 * @brief How much a tap's surface is the centre's: normals alike and the tap on the centre's tangent plane.
 */
float SurfaceWeight ( const FFilterTap InCenter, const vec3 InCenterPosition, const FFilterTap InTap, const vec3 InTapPosition )
{
    if ( InTap.Distance <= 0.0 )
    {
        return 0.0;
    }
    const float NormalWeight = pow( max( dot( InCenter.Normal, InTap.Normal ), 0.0 ), DenoiseNormalPower );
    const float PlaneOffset  = abs( dot( InCenter.Normal, InTapPosition - InCenterPosition ) );
    return NormalWeight * exp( -PlaneOffset / ( DenoisePlaneTolerance * InCenter.Distance ) );
}

/* */

/**
 * @brief Texel written to a half-float filter target: the lighting, bounded, and its standard deviation.
 */
vec4 StoreFiltered ( const vec3 InLighting, const float InVariance )
{
    return vec4( min( InLighting, vec3( DenoiseMaxStoredLighting ) ), sqrt( InVariance ) );
}

/* */

/**
 * @brief One pass of the edge-avoiding wavelet filter at the current texel.
 */
vec4 FilterWavelet ( const ivec2 InTexel )
{
    const FFilterTap Center = LoadFilterTap( InTexel );
    if ( Center.Distance <= 0.0 )
    {
        return StoreFiltered( Center.Lighting, Center.Variance );
    }

    const ivec2 LastTexel        = ivec2( Frame.Resolve.InternalExtent ) - ivec2( 1 );
    const int Step               = int( Frame.Denoise.StepWidth );
    const vec3 CenterPosition    = TapPosition( InTexel, Center.Distance );
    const float CenterLuminance  = Luminance( Center.Lighting );
    const float KernelWeights[3] = float[3]( 0.25, 0.5, 0.25 );

    FFilterTap Taps[DenoiseTapCount];
    float Weights[DenoiseTapCount];
    float SpatialWeight = 0.0;
    float SpatialMean   = 0.0;
    float SpatialSquare = 0.0;
    for ( int Index = 0; Index < DenoiseTapCount; Index++ )
    {
        const ivec2 Offset = ivec2( Index % 3 - 1, Index / 3 - 1 );
        const ivec2 Texel  = clamp( InTexel + Offset * Step, ivec2( 0 ), LastTexel );
        Taps[Index]        = LoadFilterTap( Texel );
        Weights[Index]     = KernelWeights[Offset.x + 1] * KernelWeights[Offset.y + 1] *
                             SurfaceWeight( Center, CenterPosition, Taps[Index], TapPosition( Texel, Taps[Index].Distance ) );

        const float TapLuminance = Luminance( Taps[Index].Lighting );
        SpatialWeight += Weights[Index];
        SpatialMean += Weights[Index] * TapLuminance;
        SpatialSquare += Weights[Index] * TapLuminance * TapLuminance;
    }

    /**
     * INFO: A pixel with almost no history cannot measure its noise over time: the spread of the luminance
     *       across its own surface stands in for it, on the first pass only.
     */
    float CenterVariance = Center.Variance;
    if ( Frame.Denoise.Pass == LUMEN_PT_PASS_FIRST_WAVELET && Center.Count < DenoiseSpatialVarianceHistory &&
         SpatialWeight > 0.0 )
    {
        const float Mean = SpatialMean / SpatialWeight;
        CenterVariance   = max( CenterVariance, max( SpatialSquare / SpatialWeight - Mean * Mean, 0.0 ) );
    }

    const float LuminanceTolerance = Frame.Denoise.LuminanceSigma * sqrt( CenterVariance ) + DenoiseMinLuminanceTolerance;

    vec3 Lighting     = vec3( 0.0 );
    float Variance    = 0.0;
    float TotalWeight = 0.0;
    for ( int Index = 0; Index < DenoiseTapCount; Index++ )
    {
        const float LuminanceOffset = abs( Luminance( Taps[Index].Lighting ) - CenterLuminance );
        const float TapVariance     = Index == DenoiseTapCount / 2 ? CenterVariance : Taps[Index].Variance;
        const float Weight          = Weights[Index] * exp( -LuminanceOffset / LuminanceTolerance );
        Lighting += Taps[Index].Lighting * Weight;
        Variance += TapVariance * Weight * Weight;
        TotalWeight += Weight;
    }

    if ( TotalWeight <= LUMEN_MIN_DIVISOR )
    {
        return StoreFiltered( Center.Lighting, CenterVariance );
    }
    return StoreFiltered( Lighting / TotalWeight, Variance / ( TotalWeight * TotalWeight ) );
}

/* */

/**
 * @brief Displayable colour of an output pixel.
 */
vec4 ResolvePixel ()
{
    /**
     * INFO: The accumulation may be rendered at a lower resolution than the target:
     *       nearest-neighbour upscale.
     */
    const ivec2 LastTexel = ivec2( Frame.Resolve.InternalExtent ) - ivec2( 1 );
    const ivec2 Texel     = clamp( ivec2( gl_FragCoord.xy * Frame.Resolve.RenderScale ), ivec2( 0 ), LastTexel );

    vec3 Radiance = texelFetch( FilterInput, Texel, 0 ).rgb;
    if ( Frame.Denoise.Pass == LUMEN_PT_PASS_RESOLVE_FILTERED )
    {
        Radiance *= texelFetch( Albedo, Texel, 0 ).rgb;
    }
    if ( !IsFinite( Radiance ) )
    {
        Radiance = vec3( 0.0 );
    }

    /**
     * INFO: A triangular dither of one 8-bit step hides the banding of smooth gradients (sky, soft shadows).
     */
    const uvec3 Hash   = PcgHash3( uvec3( uvec2( gl_FragCoord.xy ), 0u ) );
    const vec2 Random  = vec2( Hash.xy >> 8u ) * ( 1.0 / 16777216.0 );
    const float Dither = ( Random.x + Random.y - 1.0 ) / 255.0;

    const vec3 Display = LinearToSrgb( TonemapAces( Radiance * Frame.Resolve.Exposure ) );
    return vec4( Saturate( Display + vec3( Dither ) ), 1.0 );
}

/* */

void main ()
{
    if ( Frame.Denoise.Pass == LUMEN_PT_PASS_FIRST_WAVELET || Frame.Denoise.Pass == LUMEN_PT_PASS_WAVELET )
    {
        OutColor = FilterWavelet( ivec2( gl_FragCoord.xy ) );
        return;
    }
    OutColor = ResolvePixel();
}

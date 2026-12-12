/**
 * @file GradientNoise.glsl
 * @brief Tileable 2D gradient noise, its fractal sum and a domain-warped variant.
 * @details Every function here tiles: shifting the input by the base period (in cells) leaves the result
 *          unchanged, so a caller can wrap a scrolling offset by that period without any visible pop.
 */

#ifndef LUMEN_NOISE_GRADIENT_NOISE_GLSL
#define LUMEN_NOISE_GRADIENT_NOISE_GLSL

#include <Lumen/Core/Constants.glsl>

/** Standard deviation of WarpedGradientNoiseTiled, whose mean is zero (measured over its whole tile). */
const float WarpedGradientNoiseDeviation = 0.1225;

const int GradientFbmOctaves     = 4;
const int GradientWarpOctaves    = 2;
const float GradientWarpStrength = 1.5;
const vec2 GradientWarpOffsetX   = vec2( 5.2, 1.3 );
const vec2 GradientWarpOffsetY   = vec2( 1.7, 9.2 );
const vec2 GradientOctaveShift   = vec2( 17.0, 31.0 );

/* */

/**
 * @brief Hash of a 2D lattice point to [0, 1) (Dave Hoskins, "Hash without Sine").
 */
float HashFloat2 ( const vec2 InValue )
{
    vec3 Scrambled = fract( vec3( InValue.xyx ) * 0.1031 );
    Scrambled += dot( Scrambled, Scrambled.yzx + 33.33 );
    return fract( ( Scrambled.x + Scrambled.y ) * Scrambled.z );
}

/* */

/**
 * @brief Contribution of one lattice corner: its unit gradient dotted with the offset to the point.
 */
float GradientCorner ( const vec2 InCell, const vec2 InOffset, const float InPeriod )
{
    const float Angle = HashFloat2( mod( InCell, InPeriod ) ) * LUMEN_TWO_PI;
    return dot( vec2( cos( Angle ), sin( Angle ) ), InOffset );
}

/* */

/**
 * @brief Perlin-style gradient noise whose lattice wraps every InPeriod cells, roughly in [-0.7, 0.7].
 * @details Unlike value noise it has no lattice-aligned plateaus, and its zero mean keeps the fractal sum
 *          centred, so a coverage threshold maps to a predictable covered fraction.
 */
float GradientNoiseTiled ( const vec2 InPoint, const float InPeriod )
{
    const vec2 Cell     = floor( InPoint );
    const vec2 Fraction = InPoint - Cell;
    const vec2 Smooth   = Fraction * Fraction * Fraction * ( Fraction * ( Fraction * 6.0 - 15.0 ) + 10.0 );

    const float Corner00 = GradientCorner( Cell, Fraction, InPeriod );
    const float Corner10 = GradientCorner( Cell + vec2( 1.0, 0.0 ), Fraction - vec2( 1.0, 0.0 ), InPeriod );
    const float Corner01 = GradientCorner( Cell + vec2( 0.0, 1.0 ), Fraction - vec2( 0.0, 1.0 ), InPeriod );
    const float Corner11 = GradientCorner( Cell + vec2( 1.0, 1.0 ), Fraction - vec2( 1.0, 1.0 ), InPeriod );
    return mix( mix( Corner00, Corner10, Smooth.x ), mix( Corner01, Corner11, Smooth.x ), Smooth.y );
}

/* */

/**
 * @brief Fractal sum of InOctaves gradient-noise octaves, zero mean.
 * @details Each octave doubles the frequency and the lattice period and turns the domain by 90 degrees
 *          (with an offset that is a whole number of periods), which breaks the axis-aligned look of a plain
 *          sum while keeping the InBasePeriod tiling.
 */
float FbmGradientNoiseTiled ( const vec2 InPoint, const float InBasePeriod, const int InOctaves )
{
    float Sum       = 0.0;
    float Amplitude = 0.5;
    float Period    = InBasePeriod;
    vec2 Point      = InPoint;

    for ( int Octave = 0; Octave < InOctaves; Octave++ )
    {
        Sum += Amplitude * GradientNoiseTiled( Point, Period );
        Point = vec2( Point.y, -Point.x ) * 2.0 + GradientOctaveShift * Period;
        Period *= 2.0;
        Amplitude *= 0.5;
    }
    return Sum;
}

/* */

/**
 * @brief Domain-warped fractal gradient noise: zero mean, deviation WarpedGradientNoiseDeviation.
 * @details Two low-octave sums displace the point before the main sum (Quilez, "Domain warping"), which
 *          turns round blobs into billowing, sheared shapes. Tiles every InBasePeriod cells.
 */
float WarpedGradientNoiseTiled ( const vec2 InPoint, const float InBasePeriod )
{
    const vec2 Warp = vec2( FbmGradientNoiseTiled( InPoint + GradientWarpOffsetX, InBasePeriod, GradientWarpOctaves ),
                            FbmGradientNoiseTiled( InPoint + GradientWarpOffsetY, InBasePeriod, GradientWarpOctaves ) );
    return FbmGradientNoiseTiled( InPoint + GradientWarpStrength * Warp, InBasePeriod, GradientFbmOctaves );
}

#endif // LUMEN_NOISE_GRADIENT_NOISE_GLSL

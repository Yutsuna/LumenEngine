/**
 * @file ValueNoise.glsl
 * @brief Tileable 2D value noise and its fractal sum.
 */

#ifndef LUMEN_NOISE_VALUE_NOISE_GLSL
#define LUMEN_NOISE_VALUE_NOISE_GLSL

#define LUMEN_FBM_OCTAVES 4

/**
 * @brief Hash of a 2D lattice point to [0, 1) (Dave Hoskins, "Hash without Sine").
 */
float HashFloat2 ( const vec2 InValue )
{
    vec3 Scrambled = fract( vec3( InValue.xyx ) * 0.1031 );
    Scrambled     += dot( Scrambled, Scrambled.yzx + 33.33 );
    return fract( ( Scrambled.x + Scrambled.y ) * Scrambled.z );
}

/* */

/**
 * @brief Value noise whose lattice wraps every InPeriod cells: the pattern tiles seamlessly.
 */
float ValueNoiseTiled ( const vec2 InPoint, const float InPeriod )
{
    const vec2 Cell     = floor( InPoint );
    const vec2 Fraction = fract( InPoint );
    const vec2 Smooth   = Fraction * Fraction * ( 3.0 - 2.0 * Fraction );

    const float Corner00 = HashFloat2( mod( Cell, InPeriod ) );
    const float Corner10 = HashFloat2( mod( Cell + vec2( 1.0, 0.0 ), InPeriod ) );
    const float Corner01 = HashFloat2( mod( Cell + vec2( 0.0, 1.0 ), InPeriod ) );
    const float Corner11 = HashFloat2( mod( Cell + vec2( 1.0, 1.0 ), InPeriod ) );
    return mix( mix( Corner00, Corner10, Smooth.x ), mix( Corner01, Corner11, Smooth.x ), Smooth.y );
}

/* */

/**
 * @brief Fractal sum of LUMEN_FBM_OCTAVES octaves, in [0, 1).
 * @details Each octave doubles the frequency and the lattice period, so the whole sum tiles every
 *          InBasePeriod cells of InPoint: shifting InPoint by InBasePeriod changes nothing.
 */
float FbmValueNoiseTiled ( const vec2 InPoint, const float InBasePeriod )
{
    float Sum       = 0.0;
    float Amplitude = 0.5;
    float Period    = InBasePeriod;
    vec2 Point      = InPoint;

    for ( int Octave = 0; Octave < LUMEN_FBM_OCTAVES; Octave++ )
    {
        Sum       += Amplitude * ValueNoiseTiled( Point, Period );
        Point     *= 2.0;
        Period    *= 2.0;
        Amplitude *= 0.5;
    }
    return Sum;
}

#endif // LUMEN_NOISE_VALUE_NOISE_GLSL

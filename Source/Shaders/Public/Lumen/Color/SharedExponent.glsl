/**
 * @file SharedExponent.glsl
 * @brief Positive HDR colour packed as three mantissas sharing one exponent:
 *          - 60 bits : 3 x 18-bit mantissas, 6-bit exponent, 4 free bits
 *          - 32 bits : 3 x  9-bit mantissas, 5-bit exponent
 */

#ifndef LUMEN_COLOR_SHARED_EXPONENT_GLSL
#define LUMEN_COLOR_SHARED_EXPONENT_GLSL

/**
 * 60-bit format
 * Bit layout of the returned uvec2:
 *
 *   word0 (32 bits)                    word1 (32 bits)
 *   [ b31..b18 | b17..b0 ]             [ b31..b28 | b27..b22 | b21..b4 | b3..b0 ]
 *   [ g low 14 |   r     ]             [   free   | exp+24  |    b    | g high4 ]
 *
*/

const int  SharedExponent18Min   = -24;
const int  SharedExponent18Max   =  39;
const int  SharedExponent18Bits  =  18;
const uint SharedExponent18Limit = 262143u;     /**< 2^18 - 1 */

/** Bit positions and masks inside the packed uvec2. */

const uint SharedExponent18ShiftG     = 18u;    /** g low 14 bits start in word0 */
const uint SharedExponent18ShiftGHigh = 14u;    /** g high 4 bits -> word1 bits 0..3 */
const uint SharedExponent18ShiftB     =  4u;    /** b starts at word1 bit 4 */
const uint SharedExponent18ShiftExp   = 22u;    /** exponent starts at word1 bit 22 */
const uint SharedExponent18MaskGHigh  = 0xFu;   /** 4 bits */
const uint SharedExponent18MaskExp    = 0x3Fu;  /** 6 bits */

/**
* 32-bit format
* Bit layout of the returned uint:
*
*   [ b31..b27 | b26..b18 | b17..b9 | b8..b0 ]
*   [ exp+15  |    b     |   g     |   r   ]
*
*/

const int  SharedExponent9Min     = -15;
const int  SharedExponent9Bits    =   9;
const uint SharedExponent9Limit   = 511u;       /**< 2^9 - 1 */
const float SharedExponent9Largest = 65408.0;   /**< 511 * 2^7 */

/** Bit positions inside the packed uint. */
const uint SharedExponent9ShiftG   =  9u;
const uint SharedExponent9ShiftB   = 18u;
const uint SharedExponent9ShiftExp = 27u;

/** Below this value the colour is treated as black at every exponent. */
const float SharedExponentFloor = 1.0e-7;

/**
* Helpers
*/

/** Exact 2^InExponent for the exponents both formats use (IEEE-754 bit trick). */
float SharedExponentScale( const int InExponent )
{
    return uintBitsToFloat( uint( InExponent + 127 ) << 23u );
}

/**
 * 60-bit format
 * Pack a positive colour into 60 bits.
 * The 4 highest bits of the second word are left untouched for the caller.
 * Relative error below 4e-6.
 */
uvec2 PackSharedExponent18( const vec3 InColor )
{
    /**
     * INFO: Exponent of the dominant channel (or of the floor, for black).
     */
    int Exponent;
    frexp( max( max( InColor.r, InColor.g ), max( InColor.b, SharedExponentFloor ) ), Exponent );
    Exponent = clamp( Exponent, SharedExponent18Min, SharedExponent18Max );

    /**
     * INFO: Scale so the dominant channel fills its 18 bits: value in [2^17, 2^18).
     */
    uvec3 Mantissa = uvec3( InColor * SharedExponentScale( SharedExponent18Bits - Exponent ) + 0.5 );

    /**
    * INFO: Rounding may have pushed a mantissa to 2^18: bump the exponent and redo.
    *       Not a loop, just a single retry — the exponent is clamped above, so the
    *       only case where the retry still overflows is at Exponent == Max, where we
    *       fall through to the min() below.
    */
    if ( max( Mantissa.r, max( Mantissa.g, Mantissa.b ) ) > SharedExponent18Limit
         && Exponent < SharedExponent18Max )
    {
        Exponent++;
        Mantissa = uvec3( InColor * SharedExponentScale( SharedExponent18Bits - Exponent ) + 0.5 );
    }
    Mantissa = min( Mantissa, uvec3( SharedExponent18Limit ) );

    /**
    * INFO: word0 = r | g_low << 18
    *       word1 = g_high | b << 4 | (exp + 24) << 22
    */
    return uvec2(
        Mantissa.r | ( Mantissa.g << SharedExponent18ShiftG ),
          ( Mantissa.g >> SharedExponent18ShiftGHigh )
        | ( Mantissa.b << SharedExponent18ShiftB )
        | ( uint( Exponent - SharedExponent18Min ) << SharedExponent18ShiftExp )
    );
}

/**
 * @brief Unpack a colour produced by PackSharedExponent18 (ignores the 4 free bits).
 */
vec3 UnpackSharedExponent18( const uvec2 InPacked )
{
    const uvec3 Mantissa = uvec3(
        InPacked.x & SharedExponent18Limit,
        ( InPacked.x >> SharedExponent18ShiftG )
            | ( ( InPacked.y & SharedExponent18MaskGHigh ) << SharedExponent18ShiftGHigh ),
        ( InPacked.y >> SharedExponent18ShiftB ) & SharedExponent18Limit
    );

    const int Exponent = int( ( InPacked.y >> SharedExponent18ShiftExp ) & SharedExponent18MaskExp )
                       + SharedExponent18Min;

    return vec3( Mantissa ) * SharedExponentScale( Exponent - SharedExponent18Bits );
}

/**
 * 32-bit format
 */

/**
 * Pack a positive colour into 32 bits. Relative error below 0.2%.
 *
 * Unlike the 18-bit format, we clamp the colour (not the exponent) at the
 * top: capping every component at SharedExponent9Largest = 511 * 2^7 makes
 * frexp return an exponent <= 16, i.e. a stored field <= 31 that always fits
 * in the 5-bit slot. No post-check is needed.
 */
uint PackSharedExponent9( const vec3 InColor )
{
    const vec3 Color = min( InColor, vec3( SharedExponent9Largest ) );

    int Exponent;
    frexp( max( max( Color.r, Color.g ), max( Color.b, SharedExponentFloor ) ), Exponent );
    Exponent = max( Exponent, SharedExponent9Min );

    uvec3 Mantissa = uvec3( Color * SharedExponentScale( SharedExponent9Bits - Exponent ) + 0.5 );

    /**
     * INFO: Single retry on rounding overflow (same pattern as the 18-bit format).
     */
    if ( max( Mantissa.r, max( Mantissa.g, Mantissa.b ) ) > SharedExponent9Limit )
    {
        Exponent++;
        Mantissa = uvec3( Color * SharedExponentScale( SharedExponent9Bits - Exponent ) + 0.5 );
    }
    Mantissa = min( Mantissa, uvec3( SharedExponent9Limit ) );

    return Mantissa.r
         | ( Mantissa.g << SharedExponent9ShiftG )
         | ( Mantissa.b << SharedExponent9ShiftB )
         | ( uint( Exponent - SharedExponent9Min ) << SharedExponent9ShiftExp );
}

/**
 * @brief Unpack a colour produced by PackSharedExponent9.
 */
vec3 UnpackSharedExponent9( const uint InPacked )
{
    const uvec3 Mantissa = uvec3(
        InPacked,
        InPacked >> SharedExponent9ShiftG,
        InPacked >> SharedExponent9ShiftB
    ) & SharedExponent9Limit;

    /**
     * INFO: InPacked >> 27 yields the 5 stored exponent bits directly (no mask needed).
     */
    return vec3( Mantissa )
         * SharedExponentScale( int( InPacked >> SharedExponent9ShiftExp )
                              + SharedExponent9Min - SharedExponent9Bits );
}

#endif // LUMEN_COLOR_SHARED_EXPONENT_GLSL

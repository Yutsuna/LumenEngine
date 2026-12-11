/**
 * @file Math.glsl
 * @brief Math helpers
 */

#ifndef LUMEN_CORE_MATH_GLSL
#define LUMEN_CORE_MATH_GLSL

#include <Lumen/Core/Constants.glsl>

float Square ( const float InValue )
{
    return InValue * InValue;
}

/* */

float Cube ( const float InValue )
{
    return InValue * InValue * InValue;
}

/* */

float Pow5 ( const float InValue )
{
    const float Squared = InValue * InValue;

    return Squared * Squared * InValue;
}

/* */

float Saturate ( const float InValue )
{
    return clamp( InValue, 0.0, 1.0 );
}

/* */

vec3 Saturate ( const vec3 InValue )
{
    return clamp( InValue, vec3( 0.0 ), vec3( 1.0 ) );
}

/* */

float MaxComponent ( const vec3 InValue )
{
    return max( max( InValue.x, InValue.y ), InValue.z );
}

/* */

bool IsFinite ( const float InValue )
{
    return !isnan( InValue ) && !isinf( InValue );
}

/* */

bool IsFinite ( const vec3 InValue )
{
    return IsFinite( InValue.x ) && IsFinite( InValue.y ) && IsFinite( InValue.z );
}

/* */

/**
 * @brief Normalizes a vector, returning InFallback when it is too short to have a direction.
 */
vec3 SafeNormalize ( const vec3 InValue, const vec3 InFallback )
{
    const float LengthSquared = dot( InValue, InValue );

    return LengthSquared > LUMEN_NEARLY_ZERO ? InValue * inversesqrt( LengthSquared ) : InFallback;
}

/* */

/**
 * @brief Component-wise 1 / x that never divides by zero and never returns infinity.
 * @details Components smaller than LUMEN_MIN_DIVISOR keep their sign and are raised to it, so a ray
 *          parallel to an axis yields a huge finite inverse instead of the 0 * inf = NaN that
 *          poisons slab tests.
 */
vec3 SafeInverse ( const vec3 InValue )
{
    const vec3 Sign = mix( vec3( -1.0 ), vec3( 1.0 ), greaterThanEqual( InValue, vec3( 0.0 ) ) );

    return Sign / max( abs( InValue ), vec3( LUMEN_MIN_DIVISOR ) );
}

/* */

/**
 * @brief Builds two unit vectors orthogonal to InNormal and to each other (branchless, no singularity).
 * @details Duff et al., "Building an Orthonormal Basis, Revisited". InNormal must be normalized.
 */
void BuildOrthonormalBasis ( const vec3 InNormal, out vec3 OutTangent, out vec3 OutBitangent )
{
    const float SignZ     = InNormal.z >= 0.0 ? 1.0 : -1.0;
    const float Scale     = -1.0 / ( SignZ + InNormal.z );
    const float CrossXY   = InNormal.x * InNormal.y * Scale;

    OutTangent   = vec3( 1.0 + SignZ * InNormal.x * InNormal.x * Scale, SignZ * CrossXY, -SignZ * InNormal.x );
    OutBitangent = vec3( CrossXY, SignZ + InNormal.y * InNormal.y * Scale, -InNormal.y );
}

#endif // LUMEN_CORE_MATH_GLSL

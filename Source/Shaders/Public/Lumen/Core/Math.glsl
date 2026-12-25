/**
 * @file Math.glsl
 * @brief Math helpers
 */

#ifndef LUMEN_CORE_MATH_GLSL
#define LUMEN_CORE_MATH_GLSL

#include <Lumen/Core/Constants.glsl>

/**
 * @brief Returns the square of a value.
 */
float Square ( const float InValue )
{
    return InValue * InValue;
}

/* */

/**
 * @brief Returns the fifth power of a value.
 */
float Pow5 ( const float InValue )
{
    const float Squared = InValue * InValue;

    return Squared * Squared * InValue;
}

/* */

/**
 * @brief Returns the saturated value of a float, clamped between 0.0 and 1.0.
 */
float Saturate ( const float InValue )
{
    return clamp( InValue, 0.0, 1.0 );
}

/* */

/**
 * @brief Returns the saturated value of a vector, clamped between 0.0 and 1.0.
 */
vec3 Saturate ( const vec3 InValue )
{
    return clamp( InValue, vec3( 0.0 ), vec3( 1.0 ) );
}

/* */

/**
 * @brief Returns the maximum component of a vector.
 */
float MaxComponent ( const vec3 InValue )
{
    return max( max( InValue.x, InValue.y ), InValue.z );
}

/* */

/**
 * @brief Returns the maximum component of an unsigned integer vector.
 */
uint MaxComponent ( const uvec3 InValue )
{
    return max( max( InValue.x, InValue.y ), InValue.z );
}

/* */

/**
 * @brief Weight of a 3x3 tent filter at offset InOffset (components in [-1, 1]): 0.5 along a centred axis, 0.25 otherwise.
 */
float TentWeight3x3 ( const ivec2 InOffset )
{
    const float CenterWeight = 0.5;
    const float SideWeight   = 0.25;

    return ( InOffset.x == 0 ? CenterWeight : SideWeight ) * ( InOffset.y == 0 ? CenterWeight : SideWeight );
}

/* */

/**
 * @brief Returns whether a float is finite (not NaN or infinity).
 */
bool IsFinite ( const float InValue )
{
    return !isnan( InValue ) && !isinf( InValue );
}

/* */

/**
 * @brief Returns whether a vector is finite (not NaN or infinity).
 */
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
 * @brief Inverse of a vector, with components clamped to avoid NaN or infinity.
 */
vec3 SafeInverse ( const vec3 InValue )
{
    const vec3 Sign = mix( vec3( -1.0 ), vec3( 1.0 ), greaterThanEqual( InValue, vec3( 0.0 ) ) );

    return Sign / max( abs( InValue ), vec3( LUMEN_MIN_DIVISOR ) );
}

/* */

/**
 * @brief Builds two unit vectors orthogonal to InNormal and to each other.
 */
void BuildOrthonormalBasis ( const vec3 InNormal, out vec3 OutTangent, out vec3 OutBitangent )
{
    const float SignZ   = InNormal.z >= 0.0 ? 1.0 : -1.0;
    const float Scale   = -1.0 / ( SignZ + InNormal.z );
    const float CrossXY = InNormal.x * InNormal.y * Scale;

    OutTangent   = vec3( 1.0 + SignZ * InNormal.x * InNormal.x * Scale, SignZ * CrossXY, -SignZ * InNormal.x );
    OutBitangent = vec3( CrossXY, SignZ + InNormal.y * InNormal.y * Scale, -InNormal.y );
}

#endif // LUMEN_CORE_MATH_GLSL

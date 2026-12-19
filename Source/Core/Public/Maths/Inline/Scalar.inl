/**
 * @file Scalar.inl
 * @brief Inline implementations of the scalar helpers declared in Scalar.hpp.
 */

#pragma once

#include <Concepts/SameAs.hpp>
#include <Maths/Scalar.hpp>
#include <Templates/Bit.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

/**
 * Public
 */

constexpr Lumen::Bool Lumen::Maths::IsEqual ( const Float32 Fa, const Float32 Fb, const Float32 Tolerance ) noexcept
{
    return Abs( Fa - Fb ) <= Tolerance;
}

/* */

constexpr Lumen::Bool Lumen::Maths::IsEqual ( const Float64 Fa, const Float64 Fb, const Float64 Tolerance ) noexcept
{
    return Abs( Fa - Fb ) <= Tolerance;
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Type Lumen::Maths::Abs ( const Type V ) noexcept
{
    return std::abs( V );
}

/* */

template <typename Type> constexpr Type Lumen::Maths::Max ( const Type A, const Type B ) noexcept
{
    return std::max( A, B );
}

/* */

template <typename Type> constexpr Type Lumen::Maths::Min ( const Type A, const Type B ) noexcept
{
    return std::min( A, B );
}

/* */

template <typename Type> constexpr Type Lumen::Maths::Clamp ( const Type V, const Type Lo, const Type Hi ) noexcept
{
    return Min( Max( V, Lo ), Hi );
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Type Lumen::Maths::Floor ( const Type V ) noexcept
{
    return static_cast<Type>( std::floor( V ) );
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Type Lumen::Maths::Ceil ( const Type V ) noexcept
{
    return static_cast<Type>( std::ceil( V ) );
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Type Lumen::Maths::Sqrt ( const Type V ) noexcept
{
    return static_cast<Type>( std::sqrt( V ) );
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Lumen::Bool Lumen::Maths::IsNaN ( const Type V ) noexcept
{
    return std::isnan( V );
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Type Lumen::Maths::Infinity () noexcept
{
    return std::numeric_limits<Type>::infinity();
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Type Lumen::Maths::QuietNaN () noexcept
{
    return std::numeric_limits<Type>::quiet_NaN();
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Lumen::Bool Lumen::Maths::IsFinite ( const Type Value ) noexcept
{
    return ( Value >= MinValue<Type> ) and ( Value <= MaxValue<Type> );
}

/* */

constexpr Lumen::UInt32 Lumen::Maths::CanonicalFloatBits ( const Float32 Value ) noexcept
{
    return BitCast<UInt32>( Value == Float32{ 0 } ? Float32{ 0 } : Value );
}

/* */

constexpr Lumen::UInt64 Lumen::Maths::CanonicalFloatBits ( const Float64 Value ) noexcept
{
    return BitCast<UInt64>( Value == Float64{ 0 } ? Float64{ 0 } : Value );
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Type Lumen::Maths::WrapAngle ( const Type Value ) noexcept
{
    const Type Wrapped = static_cast<Type>( std::fmod( Value, TwoPi<Type> ) );

    if ( Wrapped >= Pi<Type> )
    {
        return Wrapped - TwoPi<Type>;
    }
    if ( Wrapped < -Pi<Type> )
    {
        return Wrapped + TwoPi<Type>;
    }
    return Wrapped;
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Type Lumen::Maths::Sin ( const Type V ) noexcept
{
    return static_cast<Type>( std::sin( static_cast<Float64>( V ) ) );
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Type Lumen::Maths::Cos ( const Type V ) noexcept
{
    return static_cast<Type>( std::cos( static_cast<Float64>( V ) ) );
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Type Lumen::Maths::Atan2 ( const Type Y, const Type X ) noexcept
{
    /**
     * INFO: Defined corner (documented): the angle of the null vector is 0 by convention — never NaN.
     */
    if ( ( Y == Type{ 0 } ) and ( X == Type{ 0 } ) )
    {
        return Type{ 0 };
    }

    Type Result;
    if constexpr ( Lumen::Concepts::CSameAs<Type, LongDouble> )
    {
        Result = static_cast<Type>( std::atan2( Y, X ) );
    }
    else
    {
        Result = static_cast<Type>( std::atan2( static_cast<Float64>( Y ), static_cast<Float64>( X ) ) );
    }

    /**
     * INFO: std::atan2(-0.0, negative) yields -Pi: normalize it to Pi, the (-Pi, Pi]
     *       endpoint documented in Scalar.hpp.
     */
    if ( Result == -Pi<Type> )
    {
        return Pi<Type>;
    }
    return Result;
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Type Lumen::Maths::Tan ( const Type V ) noexcept
{
    return static_cast<Type>( std::tan( static_cast<Float64>( V ) ) );
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Type Lumen::Maths::Exp ( const Type V ) noexcept
{
    return static_cast<Type>( std::exp( static_cast<Float64>( V ) ) );
}

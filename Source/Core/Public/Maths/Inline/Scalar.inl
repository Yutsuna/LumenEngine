/**
 * @file Scalar.inl
 * @brief Inline implementations of macros.
 */

#pragma once

#include <Concepts/SameAs.hpp>
#include <Maths/Scalar.hpp>

#include <cmath>

/**
 * Public
 */

inline Lumen::Bool Lumen::Maths::IsEqual ( const Float32 Fa, const Float32 Fb, const Float32 Tolerance ) noexcept
{
    return Abs( Fa - Fb ) <= Tolerance;
}

/* */

inline Lumen::Bool Lumen::Maths::IsEqual ( const Float64 Fa, const Float64 Fb, const Float64 Tolerance ) noexcept
{
    return Abs( Fa - Fb ) <= Tolerance;
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Type Lumen::Maths::Abs ( const Type V ) noexcept
{
    return static_cast<Type>( std::abs( V ) );
}

/* */

template <typename Type> constexpr Type Lumen::Maths::Max ( const Type A, const Type B ) noexcept
{
    return static_cast<Type>( std::max( A, B ) );
}

/* */

template <typename Type> constexpr Type Lumen::Maths::Min ( const Type A, const Type B ) noexcept
{
    return static_cast<Type>( std::min( A, B ) );
}

/* */

template <typename Type> constexpr Type Lumen::Maths::Clamp ( const Type V, const Type Lo, const Type Hi ) noexcept
{
    return Min( Max( V, Lo ), Hi );
}

/* */

template <Lumen::Concepts::CIsFloatingPoint Type> constexpr Lumen::Bool Lumen::Maths::IsFinite ( const Type Value ) noexcept
{
    return ( Value >= std::numeric_limits<Type>::lowest() ) and ( Value <= std::numeric_limits<Type>::max() );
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

namespace Lumen::Maths::Internal
{

/**
 * @brief Reduces V to R in [-pi/4, pi/4] where V = Quadrant * pi/2 + R
 * @return R => NaN for NaN / Inf / (|V| >= 1e15).
 */
constexpr Float64 ReduceHalfPi ( const Float64 V, Int32 &Quadrant ) noexcept /** NOLINT(misc-use-internal-linkage) */
{
    constexpr Float64 TwoOverPi = 6.36619772367581382433E-01;
    constexpr Float64 PiO2Hi    = 1.57079632673412561417E+00;
    constexpr Float64 PiO2Lo    = 6.07710050650619224932E-11;

    Quadrant = 0;

    /** NOTE: also catches NaN and Inf */
    if ( ( V >= 1E15 ) or ( V <= -1E15 ) )
    {
        return std::numeric_limits<Float64>::quiet_NaN();
    }

    const Float64 K = V * TwoOverPi;
    const Int64 N   = static_cast<Int64>( K >= 0.0 ? K + 0.5 : K - 0.5 ); /**< Round to nearest */

    /** NOTE: => correct modulo 4 for negatives */
    Quadrant = static_cast<Int32>( static_cast<UInt64>( N ) & 3ULL );

    const Float64 Nf = static_cast<Float64>( N );
    return ( V - ( Nf * PiO2Hi ) ) - ( Nf * PiO2Lo );
}

} // namespace Lumen::Maths::Internal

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

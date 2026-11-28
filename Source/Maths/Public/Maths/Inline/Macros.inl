/**
 * @file Macros.inl
 * @brief Inline implementations of macros.
 */

#pragma once

#include <Maths/Macros.hpp>

inline Lumen::Bool Lumen::Maths::IsEqual ( const Float32 Fa, const Float32 Fb, const Float32 Tolerance ) noexcept
{
    return Abs( Fa - Fb ) <= Tolerance;
}

inline Lumen::Bool Lumen::Maths::IsEqual ( const Float64 Fa, const Float64 Fb, const Float64 Tolerance ) noexcept
{
    return Abs( Fa - Fb ) <= Tolerance;
}

template <Lumen::Maths::Concepts::CFloatingPoint Type> constexpr Type Lumen::Maths::Abs ( const Type V ) noexcept
{
    if ( V < Type{ 0 } )
    {
        return -V;
    }
    if ( V == Type{ 0 } )
    {
        return Type{ 0 };
    }
    return V;
}

template <typename Type> constexpr Type Lumen::Maths::Max ( const Type A, const Type B ) noexcept
{
    return A < B ? B : A;
}

template <typename Type> constexpr Type Lumen::Maths::Min ( const Type A, const Type B ) noexcept
{
    return B < A ? B : A;
}

template <typename Type> constexpr Type Lumen::Maths::Clamp ( const Type V, const Type Lo, const Type Hi ) noexcept
{
    return Min( Max( V, Lo ), Hi );
}

namespace Lumen::Maths::Internal
{

    /**
     * @brief Reduces V to R in [-pi/4, pi/4] where V = Quadrant * pi/2 + R
     * @return R => NaN for NaN / Inf / (|V| >= 1e15).
     */
    constexpr Float64 ReduceHalfPi ( const Float64 V, Int32& Quadrant ) noexcept /** NOLINT(misc-use-internal-linkage) */
    {
        constexpr Float64 TwoOverPi = 6.36619772367581382433E-01;
        constexpr Float64 PiO2Hi    = 1.57079632673412561417E+00;
        constexpr Float64 PiO2Lo    = 6.07710050650619224932E-11;

        Quadrant = 0;

        /** NOTE: also catches NaN and Inf */
        if (  ( V >= 1E15 ) or ( V <= -1E15 )  )
        {
            return std::numeric_limits<Float64>::quiet_NaN();
        }

        const Float64 K = V * TwoOverPi;
        const auto    N = static_cast<std::int64_t>( K >= 0.0 ? K + 0.5 : K - 0.5 ); // round to nearest

        /** NOTE: => correct modulo 4 for negatives */
        Quadrant = static_cast<Int32>( N & 3 );

        const auto Nf = static_cast<Float64>( N );
        return ( V - (Nf * PiO2Hi) ) - (Nf * PiO2Lo);
    }

    /** @brief Minimax polynomial for sin on [-pi/4, pi/4]. */
    constexpr Float64 SinKernel ( const Float64 X ) noexcept /** NOLINT(misc-use-internal-linkage) */
    {
        constexpr Float64 S1 = -1.66666666666666324348E-01;
        constexpr Float64 S2 = 8.33333333332248946124E-03;
        constexpr Float64 S3 = -1.98412698298579493134E-04;
        constexpr Float64 S4 = 2.75573137070700676789E-06;
        constexpr Float64 S5 = -2.50507602534068634195E-08;
        constexpr Float64 S6 = 1.58969099521155010221E-10;

        const Float64 Z = X * X;
        return X + (X * Z * ( S1 + (Z * ( S2 + (Z * ( S3 + (Z * ( S4 + (Z * ( S5 + (Z * S6) )) )) )) )) ));
    }

    /** @brief Minimax polynomial for cos on [-pi/4, pi/4]. */
    constexpr Float64 CosKernel ( const Float64 X ) noexcept /** NOLINT(misc-use-internal-linkage) */
    {
        constexpr Float64 C1 = 4.16666666666666019037E-02;
        constexpr Float64 C2 = -1.38888888888741095749E-03;
        constexpr Float64 C3 = 2.48015872894767294178E-05;
        constexpr Float64 C4 = -2.75573143513906633035E-07;
        constexpr Float64 C5 = 2.08757232129817482790E-09;
        constexpr Float64 C6 = -1.13596475577881948265E-11;

        const Float64 Z = X * X;
        return 1.0 - (0.5 * Z) + (Z * Z * ( C1 + (Z * ( C2 + (Z * ( C3 + (Z * ( C4 + (Z * ( C5 + (Z * C6) )) )) )) )) ));
    }

    constexpr Float64 SinImpl ( const Float64 V ) noexcept /** NOLINT(misc-use-internal-linkage) */
    {
        Int32  Q = 0;
        const Float64 R = ReduceHalfPi( V, Q );

        switch ( Q )
        {
        case 0:  return SinKernel( R );
        case 1:  return CosKernel( R );
        case 2:  return -SinKernel( R );
        default: return -CosKernel( R );
        }
    }

    constexpr Float64 CosImpl ( const Float64 V ) noexcept /** NOLINT(misc-use-internal-linkage) */
    {
        Int32  Q = 0;
        const Float64 R = ReduceHalfPi( V, Q );

        switch ( Q )
        {
        case 0:  return CosKernel( R );
        case 1:  return -SinKernel( R );
        case 2:  return -CosKernel( R );
        default: return SinKernel( R );
        }
    }

    constexpr Float64 TanImpl ( const Float64 V ) noexcept /** NOLINT(misc-use-internal-linkage) */
    {
        Int32  Q = 0;
        const Float64 R = ReduceHalfPi( V, Q );

        const Float64 S = SinKernel( R );
        const Float64 C = CosKernel( R );

        /** NOTE: tan(R + pi/2) = -cos(R) / sin(R) */
        return static_cast<Bool>( Q & 1 ) ? -C / S : S / C;
    }

} // namespace Lumen::Maths::Internal

template <Lumen::Maths::Concepts::CFloatingPoint Type> constexpr Type Lumen::Maths::Sin ( const Type V ) noexcept
{
    return static_cast<Type>( Internal::SinImpl( static_cast<Float64>( V ) ) );
}

template <Lumen::Maths::Concepts::CFloatingPoint Type> constexpr Type Lumen::Maths::Cos ( const Type V ) noexcept
{
    return static_cast<Type>( Internal::CosImpl( static_cast<Float64>( V ) ) );
}

template <Lumen::Maths::Concepts::CFloatingPoint Type> constexpr Type Lumen::Maths::Tan ( const Type V ) noexcept
{
    return static_cast<Type>( Internal::TanImpl( static_cast<Float64>( V ) ) );
}

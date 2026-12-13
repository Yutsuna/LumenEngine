/**
 * @file PlatformTime.inl
 * @brief Inline implementations of the strong duration literals (14H, 30M, 15S).
 */

#pragma once

#include <HAL/PlatformTime.hpp>

#if defined( LUMEN_COMPILER_MSVC )
    #pragma warning( push )
    #pragma warning( disable : 4455 )

#elif defined( LUMEN_COMPILER_CLANG )
    #pragma clang diagnostic push
    #pragma clang diagnostic ignored "-Wuser-defined-literals"

#elif defined( LUMEN_COMPILER_GCC )
    #pragma GCC diagnostic push
    #pragma GCC diagnostic ignored "-Wliteral-suffix"

#endif

/**
 * NOTE: ClangFormat off because it interferes with the user-defined literal syntax.
 */

// clang-format off

/**
 * Public
 */

constexpr Lumen::Float64 Lumen::operator""ns( UInt64 Value ) noexcept
{
    return HAL::FGenericPlatformTime::ToSeconds<1.0 / 1'000'000'000.0>( Value );
}

/* */

constexpr Lumen::Float64 Lumen::operator""us( UInt64 Value ) noexcept
{
    return HAL::FGenericPlatformTime::ToSeconds<1.0 / 1'000'000.0>( Value );
}

/* */

constexpr Lumen::Float64 Lumen::operator""ms( UInt64 Value ) noexcept
{
    return HAL::FGenericPlatformTime::ToSeconds<1.0 / 1'000.0>( Value );
}

/* */

constexpr Lumen::Float64 Lumen::operator""s( UInt64 Value ) noexcept
{
    return HAL::FGenericPlatformTime::ToSeconds<1.0>( Value );
}

/* */

constexpr Lumen::Float64 Lumen::operator""min( UInt64 Value ) noexcept
{
    return HAL::FGenericPlatformTime::ToSeconds<60.0>( Value );
}

/* */

constexpr Lumen::Float64 Lumen::operator""h( UInt64 Value ) noexcept
{
    return HAL::FGenericPlatformTime::ToSeconds<3'600.0>( Value );
}

/* */

consteval Lumen::HAL::FDuration Lumen::operator""H( const UInt64 Value ) noexcept
{
    /**
     * INFO: Exact integer arithmetic: routing through Float64 loses precision at the extremes
     *       (9223372035S is off by 512 ns via double). Overflow is a compile error, not a silent
     *       wrap/saturation: the branch calls a non-constexpr trap during consteval evaluation.
     */
    if ( Value > static_cast<UInt64>( Maths::MaxValue<Int64> ) / static_cast<UInt64>( HAL::FGenericPlatformTime::NanosecondsPerHour ) )
    {
        HAL::Internal::DurationLiteralOverflow();
    }
    return HAL::FDuration{ static_cast<Int64>( Value ) * HAL::FGenericPlatformTime::NanosecondsPerHour };
}

/* */

consteval Lumen::HAL::FDuration Lumen::operator""H( const LongDouble Value ) noexcept
{
    /**
     * INFO: Floating literals trap on overflow like the integer overloads, instead of
     *       silently saturating through FromSeconds.
     */
    const LongDouble ScaledNanoseconds = Value * 3600.0L * static_cast<LongDouble>( HAL::FGenericPlatformTime::NanosecondsPerSecond );
    if ( ( not( ScaledNanoseconds == ScaledNanoseconds ) ) or ( ScaledNanoseconds >= 0X1P63L ) or
         ( ScaledNanoseconds < -0X1P63L ) ) [[unlikely]]
    {
        HAL::Internal::DurationLiteralOverflow();
    }
    return HAL::FDuration::FromSeconds( static_cast<Float64>( Value ) * 3600.0 );
}

/* */

consteval Lumen::HAL::FDuration Lumen::operator""M( const UInt64 Value ) noexcept
{
    if ( Value > static_cast<UInt64>( Maths::MaxValue<Int64> ) / static_cast<UInt64>( HAL::FGenericPlatformTime::NanosecondsPerMinute ) )
    {
        HAL::Internal::DurationLiteralOverflow();
    }
    return HAL::FDuration{ static_cast<Int64>( Value ) * HAL::FGenericPlatformTime::NanosecondsPerMinute };
}

/* */

consteval Lumen::HAL::FDuration Lumen::operator""M( const LongDouble Value ) noexcept
{
    /**
     * INFO: Floating literals trap on overflow like the integer overloads, instead of
     *       silently saturating through FromSeconds.
     */
    const LongDouble ScaledNanoseconds = Value * 60.0L * static_cast<LongDouble>( HAL::FGenericPlatformTime::NanosecondsPerSecond );
    if ( ( not( ScaledNanoseconds == ScaledNanoseconds ) ) or ( ScaledNanoseconds >= 0X1P63L ) or
         ( ScaledNanoseconds < -0X1P63L ) ) [[unlikely]]
    {
        HAL::Internal::DurationLiteralOverflow();
    }
    return HAL::FDuration::FromSeconds( static_cast<Float64>( Value ) * 60.0 );
}

/* */

consteval Lumen::HAL::FDuration Lumen::operator""S( const UInt64 Value ) noexcept
{
    if ( Value >
         static_cast<UInt64>( Maths::MaxValue<Int64> ) / static_cast<UInt64>( HAL::FGenericPlatformTime::NanosecondsPerSecond ) )
    {
        HAL::Internal::DurationLiteralOverflow();
    }
    return HAL::FDuration{ static_cast<Int64>( Value ) * HAL::FGenericPlatformTime::NanosecondsPerSecond };
}

/* */

consteval Lumen::HAL::FDuration Lumen::operator""S( const LongDouble Value ) noexcept
{
    /**
     * INFO: Floating literals trap on overflow like the integer overloads, instead of
     *       silently saturating through FromSeconds.
     */
    const LongDouble ScaledNanoseconds = Value * static_cast<LongDouble>( HAL::FGenericPlatformTime::NanosecondsPerSecond );

    if ( ( not( ScaledNanoseconds == ScaledNanoseconds ) ) or ( ScaledNanoseconds >= 0X1P63L ) or
         ( ScaledNanoseconds < -0X1P63L ) ) [[unlikely]]
    {
        HAL::Internal::DurationLiteralOverflow();
    }
    return HAL::FDuration::FromSeconds( static_cast<Float64>( Value ) );
}

#if defined( LUMEN_COMPILER_MSVC )
    #pragma warning( pop )

#elif defined( LUMEN_COMPILER_CLANG )
    #pragma clang diagnostic pop

#elif defined( LUMEN_COMPILER_GCC )
    #pragma GCC diagnostic pop

#endif

// clang-format on

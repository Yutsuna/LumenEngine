/**
 * @file GenericTime.inl
 * @brief Inline implementation of the platform-independent clock types.
 */

#pragma once

#include <HAL/Generic/GenericTime.hpp>
#include <Maths/Scalar.hpp>

/**
 * Public
 */

template <Lumen::Float64 Factor>
constexpr Lumen::Float64 Lumen::HAL::FGenericPlatformTime::ToSeconds ( const UInt64 Value ) noexcept
{
    return static_cast<Float64>( Value ) * Factor;
}

/* */

constexpr Lumen::HAL::FDuration::FDuration ( const Int64 InNanoseconds ) noexcept : Nanoseconds( InNanoseconds )
{
    /* */
}

/* */

constexpr Lumen::Float64 Lumen::HAL::FDuration::ToSeconds () const noexcept
{
    return static_cast<Float64>( Nanoseconds ) / static_cast<Float64>( FGenericPlatformTime::NanosecondsPerSecond );
}

/* */

constexpr Lumen::HAL::FDuration Lumen::HAL::FDuration::FromSeconds ( const Float64 InSeconds ) noexcept
{
    /**
     * INFO: Saturate on the scaled product (never on seconds): a bare Float64->Int64 cast is
     *       undefined for NaN or out of range, and the product of a just-below-boundary input
     *       can round up to exactly 2^63. Rounding is truncate-then-adjust on the fraction:
     *       the naive `Scaled + 0.5` misrounds values like 0.49999999999999994 (which sums to 1.0).
     */
    if ( not( InSeconds == InSeconds ) ) [[unlikely]]
    {
        /**
         * INFO: NaN: no duration — callers validate finiteness upstream.
         */
        return FDuration{ 0LL };
    }
    const Float64 Scaled = InSeconds * static_cast<Float64>( FGenericPlatformTime::NanosecondsPerSecond );
    /**
     * INFO: 2^63 exactly, as Float64.
     */
    if ( Scaled >= 0x1p63 ) [[unlikely]]
    {
        return FDuration{ Maths::MaxValue<Int64> };
    }
    if ( Scaled < -0x1p63 ) [[unlikely]]
    {
        return FDuration{ Maths::MinValue<Int64> };
    }
    Int64 Truncated        = static_cast<Int64>( Scaled );
    const Float64 Fraction = Scaled - static_cast<Float64>( Truncated );
    if ( Fraction >= 0.5 ) [[unlikely]]
    {
        Truncated += 1LL;
    }
    else if ( Fraction <= -0.5 ) [[unlikely]]
    {
        Truncated -= 1LL;
    }
    return FDuration{ Truncated };
}

/* */

constexpr Lumen::HAL::FDuration Lumen::HAL::operator+( const FDuration InLeft, const FDuration InRight ) noexcept
{
    return FDuration{ InLeft.Nanoseconds + InRight.Nanoseconds };
}

/* */

constexpr Lumen::HAL::FDuration Lumen::HAL::operator-( const FDuration InLeft, const FDuration InRight ) noexcept
{
    return FDuration{ InLeft.Nanoseconds - InRight.Nanoseconds };
}

/* */

constexpr Lumen::HAL::FDuration Lumen::HAL::operator-( const FDuration InValue ) noexcept
{
    return FDuration{ -InValue.Nanoseconds };
}

/* */

constexpr Lumen::HAL::FTimeOfDay::FTimeOfDay ( const UInt64 InNanosecondsSinceMidnight ) noexcept
    : NanosecondsSinceMidnight( InNanosecondsSinceMidnight )
{
    /* */
}

/* */

constexpr Lumen::HAL::FTimeOfDay Lumen::HAL::FTimeOfDay::FromDuration ( const FDuration InDuration ) noexcept
{
    /**
     * INFO: Signed modulo: 2^64 is NOT a multiple of NanosecondsPerDay, so a modulo-2^64
     *       reduction would misplace negative durations by hours.
     */
    constexpr Int64 DayNanoseconds = static_cast<Int64>( FGenericPlatformTime::NanosecondsPerDay );
    Int64 Remainder                = InDuration.Nanoseconds % DayNanoseconds;
    if ( Remainder < 0LL ) [[unlikely]]
    {
        Remainder += DayNanoseconds;
    }
    return FTimeOfDay{ static_cast<UInt64>( Remainder ) };
}

/* */

constexpr Lumen::HAL::FTimeOfDay Lumen::HAL::FTimeOfDay::Add ( const FDuration InDelta ) const noexcept
{
    /**
     * INFO: Reduce the delta modulo one day BEFORE adding: a near-MaxInt64 delta would
     *       overflow the Int64 addition (UBSan catches it) even though the result wraps.
     */
    const FDuration ReducedDelta = FromDuration( InDelta ).ToDuration();
    return FromDuration( ToDuration() + ReducedDelta );
}

/* */

constexpr Lumen::Float64 Lumen::HAL::FTimeOfDay::ToHours () const noexcept
{
    return static_cast<Float64>( NanosecondsSinceMidnight ) / static_cast<Float64>( FGenericPlatformTime::NanosecondsPerHour );
}

/* */

constexpr Lumen::UInt32 Lumen::HAL::FTimeOfDay::GetHours () const noexcept
{
    return static_cast<UInt32>( NanosecondsSinceMidnight / static_cast<UInt64>( FGenericPlatformTime::NanosecondsPerHour ) );
}

/* */

constexpr Lumen::UInt32 Lumen::HAL::FTimeOfDay::GetMinutes () const noexcept
{
    const UInt64 Remainder = NanosecondsSinceMidnight % static_cast<UInt64>( FGenericPlatformTime::NanosecondsPerHour );
    return static_cast<UInt32>( Remainder / static_cast<UInt64>( FGenericPlatformTime::NanosecondsPerMinute ) );
}

/* */

constexpr Lumen::Float64 Lumen::HAL::FTimeOfDay::GetSeconds () const noexcept
{
    const UInt64 Remainder = NanosecondsSinceMidnight % static_cast<UInt64>( FGenericPlatformTime::NanosecondsPerMinute );
    return static_cast<Float64>( Remainder ) / static_cast<Float64>( FGenericPlatformTime::NanosecondsPerSecond );
}

/* */

constexpr Lumen::HAL::FDuration Lumen::HAL::FTimeOfDay::ToDuration () const noexcept
{
    return FDuration{ static_cast<Int64>( NanosecondsSinceMidnight ) };
}

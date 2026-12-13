/**
 * @file GenericTime.hpp
 * @brief Platform-independent time constants shared by every FPlatformTime implementation.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <CoreExport.hpp>

namespace Lumen
{

namespace HAL
{

    /**
     * @struct FGenericPlatformTime
     * @brief Base of every platform time implementation. Holds constants only.
     */
    struct CORE_EXPORT FGenericPlatformTime
    {
        static constexpr Float64 DefaultTickRate = 1.0 / 60.0;
        static constexpr Float64 MaxTickRate     = 1.0 / 15.0;

        /** Upper bound (in seconds) accepted by Sleep(). */
        static constexpr Float64 MaxSleepSeconds = 4.0e6;

        /** Canonical duration scale shared by FDuration, FTimeOfDay and the literals. */
        static constexpr Int64 NanosecondsPerSecond = 1'000'000'000LL;
        static constexpr Int64 NanosecondsPerMinute = 60LL * NanosecondsPerSecond;
        static constexpr Int64 NanosecondsPerHour   = 60LL * NanosecondsPerMinute;
        static constexpr UInt64 NanosecondsPerDay   = 24ULL * static_cast<UInt64>( NanosecondsPerHour );

        template <Float64 Factor> [[nodiscard]] static constexpr Float64 ToSeconds ( UInt64 Value ) noexcept;
    };

    /**
     * @struct FDuration
     * @brief Strong signed duration in nanoseconds; the canonical unit of every Lumen clock.
     */
    struct CORE_EXPORT FDuration final
    {
        constexpr FDuration () noexcept = default;
        explicit constexpr FDuration ( const Int64 InNanoseconds ) noexcept;

        [[nodiscard]] constexpr Float64 ToSeconds () const noexcept;

        /** @brief Rounded, saturating conversion: infinities clamp to the corresponding bound, NaN converts to a zero duration.
         */
        [[nodiscard]] static constexpr FDuration FromSeconds ( const Float64 InSeconds ) noexcept;

        constexpr Bool operator==( const FDuration & ) const noexcept  = default;
        constexpr auto operator<=>( const FDuration & ) const noexcept = default;

        /** Raw nanosecond count (public by design: the free operators and literals need it). */
        Int64 Nanoseconds = 0;
    };

    /** @brief Sum, difference and negation of durations (free operators keep FDuration a small value type). */
    [[nodiscard]] constexpr FDuration operator+( const FDuration InLeft, const FDuration InRight ) noexcept;
    [[nodiscard]] constexpr FDuration operator-( const FDuration InLeft, const FDuration InRight ) noexcept;
    [[nodiscard]] constexpr FDuration operator-( const FDuration InValue ) noexcept;

    /**
     * @class FTimeOfDay
     * @brief A time of day on the 24-hour clock, always normalized inside [00:00:00, 24:00:00).
     * @details The value wraps at midnight in both directions (signed modulo, see .inl). No invalid value exists, so no factory
     * returns an optional.
     */
    class CORE_EXPORT FTimeOfDay final
    {
    public:

        constexpr FTimeOfDay () noexcept = default;

        /** @brief Normalizes any duration onto the 24-hour clock (negative wraps to the previous day). */
        [[nodiscard]] static constexpr FTimeOfDay FromDuration ( const FDuration InDuration ) noexcept;

        /** @brief The clock time shifted by a signed duration, wrapped at midnight. */
        [[nodiscard]] constexpr FTimeOfDay Add ( const FDuration InDelta ) const noexcept;

        /** @brief Fractional hour of day in [0, 24), the input of every sun-position formula. */
        [[nodiscard]] constexpr Float64 ToHours () const noexcept;

        [[nodiscard]] constexpr UInt32 GetHours () const noexcept;
        [[nodiscard]] constexpr UInt32 GetMinutes () const noexcept;
        [[nodiscard]] constexpr Float64 GetSeconds () const noexcept;
        [[nodiscard]] constexpr FDuration ToDuration () const noexcept;

        constexpr Bool operator==( const FTimeOfDay & ) const noexcept  = default;
        constexpr auto operator<=>( const FTimeOfDay & ) const noexcept = default;

    private:

        explicit constexpr FTimeOfDay ( const UInt64 InNanosecondsSinceMidnight ) noexcept;

        UInt64 NanosecondsSinceMidnight = 0ULL;
    };

    namespace Internal
    {

        /**
         * @brief Overflow trap for the consteval duration literals: declared, NEVER defined, NEVER called at runtime.
         * @details Calling a non-constexpr function inside a consteval literal operator makes
         *          constant evaluation ill-formed — an overflowing literal is therefore a
         *          compile error. This is the zero-throw idiom: no throw statement exists
         *          anywhere in this header (engine rule: zero exceptions, by paradigm).
         */
        [[noreturn]] void DurationLiteralOverflow () noexcept;

    } // namespace Internal

} // namespace HAL

} // namespace Lumen

#include "Inline/GenericTime.inl"

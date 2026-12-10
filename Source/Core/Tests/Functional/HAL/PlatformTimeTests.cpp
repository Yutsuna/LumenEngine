/**
 * @file PlatformTimeTests.cpp
 * @brief Functional tests for FPlatformTime.
 */

#include <Tests/UnitTest.hpp>

#include <HAL/PlatformTime.hpp>
#include <Maths/Scalar.hpp>

#include <limits>

namespace Lumen
{

namespace
{

    LUMEN_TEST( FPlatformTime_Seconds, StartsNearZero )
    {
        const Float64 Now = HAL::FPlatformTime::Seconds();

        /**
         * INFO: "since the application started". it cannot be negative, and a CI run never
         *        lives for more than a day, so any value within that window is coherent.
         */
        LUMEN_CHECK_TRUE( Now >= 0.0 );
        LUMEN_CHECK_TRUE( Now < 86400.0 );
    }

    LUMEN_TEST( FPlatformTime_Seconds, IsMonotonic )
    {
        const Float64 First  = HAL::FPlatformTime::Seconds();
        const Float64 Second = HAL::FPlatformTime::Seconds();
        const Float64 Third  = HAL::FPlatformTime::Seconds();

        LUMEN_CHECK_TRUE( Second >= First );
        LUMEN_CHECK_TRUE( Third >= Second );
    }

    LUMEN_TEST( FPlatformTime_Seconds, AdvancesDuringSleep )
    {
        const Float64 Start = HAL::FPlatformTime::Seconds();
        HAL::FPlatformTime::Sleep( 0.05 );
        const Float64 End = HAL::FPlatformTime::Seconds();

        LUMEN_CHECK_TRUE( End > Start );
        LUMEN_CHECK_TRUE( ( End - Start ) >= 0.03 );
    }

    LUMEN_TEST( FPlatformTime_NowNanoseconds, IsUnixEpochBased )
    {
        const UInt64 Nanos = HAL::FPlatformTime::NowNanoseconds();

        /**
         * INFO: unix epoch in ns 1.6e18 ≈ Sept 2020, 5.0e18 ≈ year 2128.
         *        Any CI run lands squarely inside this window.
         */
        LUMEN_CHECK_TRUE( Nanos > 1'600'000'000'000'000'000ULL );
        LUMEN_CHECK_TRUE( Nanos < 5'000'000'000'000'000'000ULL );
    }

    LUMEN_TEST( FPlatformTime_NowNanoseconds, AdvancesDuringSleep )
    {
        const UInt64 Start = HAL::FPlatformTime::NowNanoseconds();
        HAL::FPlatformTime::Sleep( 0.05 );
        const UInt64 End = HAL::FPlatformTime::NowNanoseconds();

        LUMEN_CHECK_TRUE( End > Start );

        const UInt64 ElapsedNanos = End - Start;
        LUMEN_CHECK_TRUE( ElapsedNanos >= 30000000ULL );
    }

    LUMEN_TEST( FPlatformTime_Sleep, ZeroIsSafe )
    {
        HAL::FPlatformTime::Sleep( 0.0 );
        LUMEN_CHECK_TRUE( true );
    }

    LUMEN_TEST( FPlatformTime_Constants, TickRatesAreCoherent )
    {
        /**
         * INFO: DefaultTickRate = 1/60 (60 FPS), MaxTickRate = 1/15 (≈ 15 FPS floor).
         *        The MaxTickRate is the upper bound on delta-seconds, i.e. a lower bound on FPS.
         */
        LUMEN_CHECK_TRUE( HAL::FPlatformTime::DefaultTickRate > 0.0 );
        LUMEN_CHECK_TRUE( HAL::FPlatformTime::DefaultTickRate < 1.0 );
        LUMEN_CHECK_TRUE( HAL::FPlatformTime::MaxTickRate > 0.0 );
        LUMEN_CHECK_TRUE( HAL::FPlatformTime::MaxTickRate < 1.0 );
        LUMEN_CHECK_TRUE( HAL::FPlatformTime::DefaultTickRate < HAL::FPlatformTime::MaxTickRate );

        /** 1/60 ≈ 0.016667 */
        LUMEN_CHECK_TRUE( HAL::FPlatformTime::DefaultTickRate > 0.015 );
        LUMEN_CHECK_TRUE( HAL::FPlatformTime::DefaultTickRate < 0.018 );

        /** 1/15 ≈ 0.066667 */
        LUMEN_CHECK_TRUE( HAL::FPlatformTime::MaxTickRate > 0.065 );
        LUMEN_CHECK_TRUE( HAL::FPlatformTime::MaxTickRate < 0.070 );
    }

    LUMEN_TEST( FTimeOfDayWrap, NegativeDurationsLandExactly )
    {
        const HAL::FTimeOfDay Midnight = HAL::FTimeOfDay::FromDuration( 0S );

        LUMEN_CHECK_EQ( Midnight.Add( -1S ).ToDuration().Nanoseconds, 86'399'000'000'000LL );
        LUMEN_CHECK_EQ( Midnight.Add( -1S ).GetHours(), 23U );
        LUMEN_CHECK_EQ( Midnight.Add( -1S ).GetMinutes(), 59U );
        LUMEN_CHECK( Maths::IsEqual( Midnight.Add( -1S ).GetSeconds(), 59.0 ) );

        LUMEN_CHECK_EQ( Midnight.Add( -2M ).ToDuration().Nanoseconds, 86'280'000'000'000LL );
        LUMEN_CHECK_EQ( Midnight.Add( -14H ).GetHours(), 10U );
        LUMEN_CHECK_EQ( Midnight.Add( -14H ).GetMinutes(), 0U );

        /**
         * INFO: Forward wrap past midnight and fractional hours stay exact.
         */
        LUMEN_CHECK_EQ( Midnight.Add( 25H ).GetHours(), 1U );
        LUMEN_CHECK( Maths::IsEqual( HAL::FTimeOfDay::FromDuration( 14H + 30M ).ToHours(), 14.5 ) );
        LUMEN_CHECK( Maths::IsEqual( Midnight.Add( -1S ).ToHours(), 86'399.0 / 3'600.0 ) );

        /**
         * INFO: Near-extreme delta: reduced modulo a day before adding, so no Int64 overflow (UBSan build).
         */
        LUMEN_CHECK( Midnight.Add( HAL::FDuration{ Maths::MaxValue<Int64> } ).GetHours() < 24U );
        LUMEN_CHECK( Midnight.Add( HAL::FDuration{ Maths::MinValue<Int64> } ).GetHours() < 24U );

        /**
         * INFO: Extreme deltas land on the exact expected times of day, not merely inside [0, 24).
         */
        LUMEN_CHECK_EQ( Midnight.Add( HAL::FDuration{ Maths::MaxValue<Int64> } ).ToDuration().Nanoseconds,
                        85'636'854'775'807LL ); /* 23:47:16.854775807 */
        LUMEN_CHECK_EQ( Midnight.Add( HAL::FDuration{ Maths::MinValue<Int64> } ).ToDuration().Nanoseconds,
                        763'145'224'192LL ); /* 00:12:43.145224192 */
    }

    LUMEN_TEST( FDurationConversion, RoundsAndSaturates )
    {
        LUMEN_CHECK( Maths::IsEqual( ( 0.3S ).ToSeconds(), 0.3 ) );
        LUMEN_CHECK_EQ( HAL::FDuration::FromSeconds( 0.3 ).Nanoseconds, 300'000'000LL );
        LUMEN_CHECK_EQ( HAL::FDuration::FromSeconds( -0.3 ).Nanoseconds, -300'000'000LL );

        /**
         * INFO: Half-nanosecond ties round away from zero (truncate-then-adjust on the fraction),
         *       never the naive `Scaled + 0.5` which misrounds just-below-tie values.
         */
        LUMEN_CHECK_EQ( HAL::FDuration::FromSeconds( 5.0e-10 ).Nanoseconds, 1LL );
        LUMEN_CHECK_EQ( HAL::FDuration::FromSeconds( -5.0e-10 ).Nanoseconds, -1LL );
        LUMEN_CHECK_EQ( HAL::FDuration::FromSeconds( 1.5e-9 ).Nanoseconds, 2LL );
        LUMEN_CHECK_EQ( HAL::FDuration::FromSeconds( -1.5e-9 ).Nanoseconds, -2LL );
        LUMEN_CHECK_EQ( HAL::FDuration::FromSeconds( 1.0e30 ).Nanoseconds, Maths::MaxValue<Int64> );
        LUMEN_CHECK_EQ( HAL::FDuration::FromSeconds( -1.0e30 ).Nanoseconds, Maths::MinValue<Int64> );

        /**
         * INFO: Non-finite contract: infinities clamp to the corresponding bound, NaN converts
         *       to a zero duration (never a bare cast, which would be undefined).
         */
        LUMEN_CHECK_EQ( HAL::FDuration::FromSeconds( std::numeric_limits<Float64>::infinity() ).Nanoseconds,
                        Maths::MaxValue<Int64> );
        LUMEN_CHECK_EQ( HAL::FDuration::FromSeconds( -std::numeric_limits<Float64>::infinity() ).Nanoseconds,
                        Maths::MinValue<Int64> );
        LUMEN_CHECK_EQ( HAL::FDuration::FromSeconds( std::numeric_limits<Float64>::quiet_NaN() ).Nanoseconds, 0LL );
        LUMEN_CHECK( 1.5H == 90M );
        LUMEN_CHECK( 16H - 1H == 15H );
        /**
         * INFO: exact integer literal path, no Float64 detour.
         */
        LUMEN_CHECK_EQ( ( 9223372035S ).Nanoseconds, 9223372035LL * 1'000'000'000LL );
    }

} // namespace

} // namespace Lumen

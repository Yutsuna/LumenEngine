/**
 * @file EngineFrameLimiterTests.cpp
 * @brief Functional tests for the live-adjustable frame limiter.
 */

#include <Engine/EngineRuntimeLoop.hpp>

#include <HAL/PlatformTime.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

LUMEN_TEST( EngineFrameLimiter, SetMaxFrameRateChangesTheFrameBudget )
{
    Runtime::Internal::FFrameLimiter Limiter{ 60U };
    LUMEN_CHECK_EQ( Limiter.FrameBudget, 1.0 / 60.0 );

    Limiter.SetMaxFrameRate( 30U );
    LUMEN_CHECK_EQ( Limiter.MaxFrameRate, 30U );
    LUMEN_CHECK_EQ( Limiter.FrameBudget, 1.0 / 30.0 );

    Limiter.SetMaxFrameRate( 0U );
    LUMEN_CHECK_EQ( Limiter.FrameBudget, 0.0 );
}

LUMEN_TEST( EngineFrameLimiter, AnUnchangedRateKeepsTheRunningDeadline )
{
    Runtime::Internal::FFrameLimiter Limiter{ 60U };
    const Float64 Deadline = Limiter.NextDeadline;

    Limiter.SetMaxFrameRate( 60U );
    LUMEN_CHECK_EQ( Limiter.NextDeadline, Deadline );
}

LUMEN_TEST( EngineFrameLimiter, ALiftedCapDoesNotLeaveAStaleDeadlineBehind )
{
    Runtime::Internal::FFrameLimiter Limiter{ 0U };
    const Float64 Constructed = Limiter.NextDeadline;

    /**
     * INFO: Uncapped waits never advance the deadline; capping later must restart it from now,
     *       or the first capped frames would be released at once to "catch up".
     */
    HAL::FPlatformTime::Sleep( 0.01 );
    Limiter.SetMaxFrameRate( 30U );
    LUMEN_CHECK_TRUE( Limiter.NextDeadline > Constructed );
}

LUMEN_TEST( EngineFrameLimiter, ACapOfThirtyHoldsSixFramesToAtLeastTwoTenthsOfASecond )
{
    const Float64 Start = HAL::FPlatformTime::Seconds();

    Runtime::Internal::FFrameLimiter Limiter{ 0U };
    Limiter.SetMaxFrameRate( 30U );
    for ( UInt32 Frame = 0U; Frame < 6U; ++Frame )
    {
        Limiter.Wait();
    }

    /** NOTE: Only a lower bound is asserted: the limiter never releases a frame early. */
    LUMEN_CHECK_TRUE( HAL::FPlatformTime::Seconds() - Start >= 0.2 );
}

} // namespace Lumen

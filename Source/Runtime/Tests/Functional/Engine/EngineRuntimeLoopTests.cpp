/**
 * @file EngineRuntimeLoopTests.cpp
 * @brief Functional tests of the counters the engine loop adds up.
 */

#include <Engine/EngineRuntimeLoop.hpp>

#include <HAL/PlatformTime.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    struct FBlockOnce final
    {
        Float64 Seconds = 0.0;

        void OnUpdate ( const Runtime::FBusFrameTick &InTick ) noexcept
        {
            LargestDelta = InTick.DeltaSeconds > LargestDelta ? InTick.DeltaSeconds : LargestDelta;
            HAL::FPlatformTime::Sleep( Seconds );
            Seconds = 0.0;
        }

        Float64 LargestDelta = 0.0;
    };

    /* */

    [[nodiscard]] Runtime::FRuntimeLoopCounters
    RunLoop ( const UInt64 InTickCount, const UInt32 InMaxFrameRate, FBlockOnce &InOutBlock )
    {
        Runtime::FEngineBus Bus;
        Bus.Advertise( Topics::Frame::Input, "Test" );
        Bus.Advertise( Topics::Frame::Update, "Test" );
        Bus.Advertise( Topics::Frame::PreRender, "Test" );
        const FSubscription Subscription = Bus.Subscribe<&FBlockOnce::OnUpdate>( Topics::Frame::Update, &InOutBlock, "Test" );

        const Runtime::FRuntimeConfig Config{ .MaxFrames = InTickCount };
        Runtime::FRuntimeLoopCounters Counters;
        Bool bExitRequested = false;
        Bool bInterrupted   = false;
        Runtime::Internal::FEngineRuntimeLoop Loop( Bus, Config, InMaxFrameRate, Counters, bExitRequested, bInterrupted );
        LUMEN_CHECK_EQ( Loop.Run( {} ).FrameCount, InTickCount );
        return Counters;
    }

} // namespace

LUMEN_TEST( EngineRuntimeLoop, TheLimiterCountsAsElapsedNotAsBusy )
{
    FBlockOnce Nothing;
    const Runtime::FRuntimeLoopCounters Counters = RunLoop( 7ULL, 30U, Nothing );

    /** NOTE: The seventh tick ends the run before it can be counted. */
    LUMEN_CHECK_EQ( Counters.TickCount, 6ULL );
    LUMEN_CHECK_TRUE( Counters.ElapsedSeconds >= 0.19 );
    LUMEN_CHECK_TRUE( Counters.BusySeconds < Counters.ElapsedSeconds * 0.5 );
}

LUMEN_TEST( EngineRuntimeLoop, ABlockedTickIsCountedInFullAlthoughItsDeltaIsCapped )
{
    FBlockOnce Block{ .Seconds = 0.2 };
    const Runtime::FRuntimeLoopCounters Counters = RunLoop( 3ULL, 0U, Block );

    LUMEN_CHECK_EQ( Counters.TickCount, 2ULL );
    LUMEN_CHECK_TRUE( Counters.WorstTickSeconds >= 0.2 );
    LUMEN_CHECK_TRUE( Counters.BusySeconds >= 0.2 );
    LUMEN_CHECK_TRUE( Block.LargestDelta <= Runtime::FRuntimeConfig{}.MaxFrameTime );
}

} // namespace Lumen

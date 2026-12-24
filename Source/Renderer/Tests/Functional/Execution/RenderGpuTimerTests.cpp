/**
 * @file RenderGpuTimerTests.cpp
 * @brief The GPU time of a frame on a Null device: one tick between two timestamps, a tick being one nanosecond.
 */

#include <Device/NullDevice.hpp>
#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <Renderer/Execution/RenderGpuTimer.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    /** @brief A timer and one command list, recorded again for each frame. */
    struct FTimerFixture final
    {
        explicit FTimerFixture ( RHI::Tests::FNullDeviceDesc InDesc = {} )
            : Device( std::move( InDesc ) ), Allocator( *Device.CreateCommandAllocator( RHI::ERHIQueueType::Graphics ) ),
              CommandList( *Device.CreateCommandList( Allocator ) ), Timer( FRenderGpuTimer::Create( Device ) )
        {
            /* */
        }

        /** @brief Records a frame; its commands stay valid whatever the timer could do. */
        void Record ()
        {
            LUMEN_CHECK_HAS_VALUE( CommandList->Reset() );
            LUMEN_CHECK_HAS_VALUE( CommandList->Begin() );
            Timer.Begin( *CommandList );
            Timer.End( *CommandList );
            LUMEN_CHECK_HAS_VALUE( CommandList->End() );
        }

        void Submit ( const UInt64 InValue )
        {
            Record();
            Timer.Commit( InValue );
        }

        /** @return Frames measured so far. */
        [[nodiscard]] UInt64 Collect ( const UInt64 InCompleted ) noexcept
        {
            Timer.Collect( RHI::FRHITimelineValue{ InCompleted }, Status );
            return Status.GpuTimedFrameCount;
        }

        RHI::Tests::FNullDevice Device;
        TSharedRef<RHI::IRHICommandAllocator> Allocator;
        TSharedRef<RHI::IRHICommandList> CommandList;
        FRenderGpuTimer Timer;
        FRenderFrameStatus Status;
    };

    /* */

    /** @brief A device whose InOperation fails once, the InOccurrence-th time. */
    [[nodiscard]] RHI::Tests::FNullDeviceDesc MakeFaultyDesc ( const FStringView InOperation, const UInt32 InOccurrence ) noexcept
    {
        RHI::Tests::FNullDeviceDesc Desc;
        Desc.FaultPlan->AddFailure( InOperation, InOccurrence, RHI::MakeRHIInvalidQuery( "Injected" ) );
        return Desc;
    }

} // namespace

LUMEN_TEST( FRenderGpuTimer, AddsTheTimeOfEachFinishedFrameOnce )
{
    FTimerFixture Fixture;
    Fixture.Submit( 1ULL );
    LUMEN_CHECK_EQ( Fixture.Collect( 1ULL ), 1ULL );
    LUMEN_CHECK_EQ( Fixture.Collect( 1ULL ), 1ULL );
    LUMEN_CHECK_EQ( Fixture.Status.GpuBusyNanoseconds, 1ULL );

    for ( UInt64 Value = 2ULL; Value <= 10ULL; ++Value )
    {
        Fixture.Submit( Value );
        LUMEN_CHECK_EQ( Fixture.Collect( Value ), Value );
    }
    LUMEN_CHECK_EQ( Fixture.Status.GpuBusyNanoseconds, 10ULL );
}

LUMEN_TEST( FRenderGpuTimer, TwoFramesCanBeOnTheirWayAndAThirdIsNotMeasured )
{
    FTimerFixture Fixture;
    Fixture.Submit( 1ULL );
    Fixture.Submit( 2ULL );
    Fixture.Submit( 3ULL );

    LUMEN_CHECK_EQ( Fixture.Collect( 0ULL ), 0ULL );
    LUMEN_CHECK_EQ( Fixture.Collect( 1ULL ), 1ULL );
    LUMEN_CHECK_EQ( Fixture.Collect( 3ULL ), 2ULL );
    Fixture.Submit( 4ULL );
    LUMEN_CHECK_EQ( Fixture.Collect( 4ULL ), 3ULL );
}

LUMEN_TEST( FRenderGpuTimer, LateTimestampsAreReadTheNextTime )
{
    FTimerFixture Fixture( MakeFaultyDesc( "ReadResults", 1U ) );
    Fixture.Submit( 1ULL );
    LUMEN_CHECK_EQ( Fixture.Collect( 1ULL ), 0ULL );
    LUMEN_CHECK_EQ( Fixture.Collect( 1ULL ), 1ULL );
}

LUMEN_TEST( FRenderGpuTimer, ATimestampTheBackendGaveUpOnIsNotATime )
{
    RHI::Tests::FNullDeviceDesc Desc;
    Desc.FirstQueryValue = 0ULL;
    FTimerFixture Fixture( Desc );
    Fixture.Submit( 1ULL );
    LUMEN_CHECK_EQ( Fixture.Collect( 1ULL ), 0ULL );
    LUMEN_CHECK_EQ( Fixture.Status.GpuBusyNanoseconds, 0ULL );

    Fixture.Submit( 2ULL );
    LUMEN_CHECK_EQ( Fixture.Collect( 2ULL ), 1ULL );
    LUMEN_CHECK_EQ( Fixture.Status.GpuBusyNanoseconds, 1ULL );
}

LUMEN_TEST( FRenderGpuTimer, AFrameThatWasNotSubmittedLeavesNothingBehind )
{
    FTimerFixture Fixture;
    Fixture.Submit( 1ULL );
    Fixture.Record();
    Fixture.Timer.Discard();
    LUMEN_CHECK_EQ( Fixture.Collect( 9ULL ), 0ULL );

    Fixture.Submit( 10ULL );
    LUMEN_CHECK_EQ( Fixture.Collect( 10ULL ), 1ULL );
}

LUMEN_TEST( FRenderGpuTimer, ARefusedTimestampOnlyLosesItsFrame )
{
    for ( const UInt32 Occurrence : { 1U, 2U } )
    {
        FTimerFixture Fixture( MakeFaultyDesc( "BeginQuery", Occurrence ) );
        Fixture.Submit( 1ULL );
        LUMEN_CHECK_EQ( Fixture.Collect( 1ULL ), 0ULL );
        Fixture.Submit( 2ULL );
        LUMEN_CHECK_EQ( Fixture.Collect( 2ULL ), 1ULL );
    }
}

LUMEN_TEST( FRenderGpuTimer, MeasuresNothingWithoutTimestamps )
{
    RHI::Tests::FNullDeviceDesc Unsupported;
    Unsupported.Adapter.Capabilities.Features = RHI::ERHICapabilityFlags::DynamicRendering;
    for ( const RHI::Tests::FNullDeviceDesc &Desc : { Unsupported, MakeFaultyDesc( "CreateQueryPool", 1U ) } )
    {
        FTimerFixture Fixture( Desc );
        Fixture.Submit( 1ULL );
        LUMEN_CHECK_EQ( Fixture.Collect( 1ULL ), 0ULL );
        Fixture.Timer.Discard();
    }
}

} // namespace Lumen

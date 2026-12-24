/**
 * @file DebugSamplerTests.cpp
 * @brief Functional tests of the debug statistics made from two known readings: no clock, exact values.
 */

#include <Debug/DebugSampler.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    using Runtime::Internal::FDebugSample;
    using Runtime::Internal::MakeDebugStats;

    /** @brief Half a second before MakeCurrent. Every duration is a power of two, so that results are exact. */
    [[nodiscard]] FDebugSample MakePrevious () noexcept
    {
        FDebugSample Sample;
        Sample.Seconds          = 10.0;
        Sample.LogicalCoreCount = 8U;
        Sample.Loop             = {
            .TickCount = 100ULL, .ElapsedSeconds = 4.0, .BusySeconds = 1.0, .WorstTickSeconds = 3.0, .ModuleCount = 7ULL };
        Sample.Bus = { .ServiceCount = 3ULL, .TopicCount = 9ULL, .DroppedCommandCount = 1ULL };
        Sample.Resources.Emplace(
            HAL::FResourceUsage{ .ProcessCpuSeconds = 2.0, .ProcessBytes = 100ULL, .SystemTotalBytes = 1000ULL } );
        Sample.Worlds.Emplace(
            FWorldStatistics{ .WorldCount = 1ULL, .ActorCount = 1ULL, .EntityCount = 1ULL, .MeshCount = 1ULL } );
        Sample.Render.Emplace( FRenderFrameStatus{
            .PresentCount          = 32ULL,
            .DrawCallCount         = 1000ULL,
            .RenderedFrameCount    = 40ULL,
            .RenderBusyNanoseconds = 5'000'000ULL,
            .GpuTimedFrameCount    = 36ULL,
            .GpuBusyNanoseconds    = 9'000'000ULL,
        } );
        Sample.PresentSeconds = 9.75;
        return Sample;
    }

    /* */

    [[nodiscard]] FDebugSample MakeCurrent () noexcept
    {
        FDebugSample Sample;
        Sample.Seconds          = 10.5;
        Sample.LogicalCoreCount = 8U;
        Sample.Loop             = {
            .TickCount = 164ULL, .ElapsedSeconds = 4.5, .BusySeconds = 1.125, .WorstTickSeconds = 0.25, .ModuleCount = 8ULL };
        Sample.Bus = { .ServiceCount = 4ULL, .TopicCount = 12ULL, .DroppedCommandCount = 5ULL };
        Sample.Resources.Emplace(
            HAL::FResourceUsage{ .ProcessCpuSeconds = 3.0, .ProcessBytes = 300ULL, .SystemTotalBytes = 1000ULL } );
        Sample.Worlds.Emplace(
            FWorldStatistics{ .WorldCount = 2ULL, .ActorCount = 87ULL, .EntityCount = 64ULL, .MeshCount = 61ULL } );
        Sample.Render.Emplace( FRenderFrameStatus{
            .Technique             = ERenderTechnique::PathTracing,
            .DroppedSnapshotCount  = 21ULL,
            .RejectedCommandCount  = 3ULL,
            .PresentCount          = 40ULL,
            .DrawCallCount         = 1504ULL,
            .ProxyCount            = 60ULL,
            .RejectedProxyCount    = 2ULL,
            .RenderedFrameCount    = 48ULL,
            .RenderBusyNanoseconds = 9'000'000ULL,
            .GpuTimedFrameCount    = 40ULL,
            .GpuBusyNanoseconds    = 34'000'000ULL,
            .VideoMemoryBytes      = 500ULL,
            .VideoMemoryTotalBytes = 2000ULL,
            .Extent                = { .Width = 2560U, .Height = 1440U },
        } );
        Sample.PresentSeconds      = 10.25;
        Sample.WorstPresentSeconds = 0.125;
        return Sample;
    }

    /* */

    [[nodiscard]] FDebugStats MakeStats ( const FDebugSample &InPrevious, const FDebugSample &InCurrent ) noexcept
    {
        return MakeDebugStats( TOptional<FDebugSample>( InPrevious ), InCurrent );
    }

    /* */

    /** @brief What limits images of 62.5 ms when each work of one image takes the given time. */
    [[nodiscard]] EDebugBottleneck FindBottleneck ( const Float64 InMainMilliseconds,
                                                    const UInt64 InRenderMilliseconds,
                                                    const UInt64 InGpuMilliseconds,
                                                    const Bool bInFrameCapped ) noexcept
    {
        constexpr UInt64 NanosecondsPerMillisecond = 1'000'000ULL;
        const FDebugSample Previous                = MakePrevious();
        FDebugSample Current                       = MakeCurrent();
        Current.Loop.BusySeconds                   = Previous.Loop.BusySeconds + 64.0 * InMainMilliseconds / 1000.0;
        Current.Render->RenderBusyNanoseconds =
            Previous.Render->RenderBusyNanoseconds + 8ULL * InRenderMilliseconds * NanosecondsPerMillisecond;
        Current.Render->GpuBusyNanoseconds =
            Previous.Render->GpuBusyNanoseconds + 4ULL * InGpuMilliseconds * NanosecondsPerMillisecond;
        Current.bFrameCapped = bInFrameCapped;
        return MakeStats( Previous, Current ).Load.Bottleneck;
    }

} // namespace

LUMEN_TEST( DebugSampler, AveragesCoverTheTimeBetweenTheTwoReadings )
{
    const FDebugStats Stats = MakeStats( MakePrevious(), MakeCurrent() );

    LUMEN_CHECK_EQ( *Stats.Frame.TickRate, 128.0 );
    LUMEN_CHECK_EQ( *Stats.Frame.TickMilliseconds, 7.8125 );
    LUMEN_CHECK_EQ( *Stats.Frame.WorstTickMilliseconds, 250.0 );
    LUMEN_CHECK_EQ( *Stats.Frame.FrameRate, 16.0 );
    LUMEN_CHECK_EQ( *Stats.Frame.FrameMilliseconds, 62.5 );
    LUMEN_CHECK_EQ( *Stats.Frame.WorstFrameMilliseconds, 125.0 );
    LUMEN_CHECK_EQ( *Stats.Load.MainThreadMilliseconds, 1.953125 );
    LUMEN_CHECK_EQ( *Stats.Load.RenderThreadMilliseconds, 0.5 );
    LUMEN_CHECK_EQ( *Stats.Load.GpuMilliseconds, 6.25 );
    LUMEN_CHECK_EQ( *Stats.Load.CpuPercent, 25.0 );
    LUMEN_CHECK_EQ( *Stats.Load.GpuPercent, 10.0 );
    LUMEN_CHECK_EQ( *Stats.Content.DrawCalls, 63ULL );
}

LUMEN_TEST( DebugSampler, TotalsComeFromTheLastReading )
{
    const FDebugStats Stats = MakeStats( MakePrevious(), MakeCurrent() );

    LUMEN_CHECK_EQ( *Stats.Frame.Width, 2560U );
    LUMEN_CHECK_EQ( *Stats.Frame.Height, 1440U );
    LUMEN_CHECK_EQ( *Stats.Frame.Technique, ERenderTechnique::PathTracing );
    LUMEN_CHECK_EQ( *Stats.Memory.ProcessBytes, 300ULL );
    LUMEN_CHECK_EQ( *Stats.Memory.SystemTotalBytes, 1000ULL );
    LUMEN_CHECK_EQ( *Stats.Memory.VideoBytes, 500ULL );
    LUMEN_CHECK_EQ( *Stats.Memory.VideoTotalBytes, 2000ULL );
    LUMEN_CHECK_EQ( *Stats.Content.Worlds, 2ULL );
    LUMEN_CHECK_EQ( *Stats.Content.Actors, 87ULL );
    LUMEN_CHECK_EQ( *Stats.Content.Entities, 64ULL );
    LUMEN_CHECK_EQ( *Stats.Content.Meshes, 61ULL );
    LUMEN_CHECK_EQ( *Stats.Content.Proxies, 60ULL );
    LUMEN_CHECK_EQ( *Stats.Content.Services, 4ULL );
    LUMEN_CHECK_EQ( *Stats.Content.Topics, 12ULL );
    LUMEN_CHECK_EQ( *Stats.Content.Modules, 8ULL );
    LUMEN_CHECK_EQ( *Stats.Health.DroppedCommands, 5ULL );
    LUMEN_CHECK_EQ( *Stats.Health.RejectedProxies, 2ULL );
    LUMEN_CHECK_EQ( *Stats.Health.RejectedRenderCommands, 3ULL );
    LUMEN_CHECK_EQ( *Stats.Health.DroppedSnapshots, 21ULL );
}

LUMEN_TEST( DebugSampler, AFirstReadingHasTotalsButNoAverage )
{
    const FDebugStats Stats = MakeDebugStats( {}, MakeCurrent() );

    LUMEN_CHECK_EQ( *Stats.Content.Actors, 87ULL );
    LUMEN_CHECK_EQ( *Stats.Frame.Width, 2560U );
    LUMEN_CHECK_FALSE( Stats.Frame.TickRate.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Frame.TickMilliseconds.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Frame.WorstTickMilliseconds.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Frame.FrameRate.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Frame.FrameMilliseconds.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Frame.WorstFrameMilliseconds.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Load.MainThreadMilliseconds.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Load.RenderThreadMilliseconds.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Load.GpuMilliseconds.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Load.CpuPercent.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Load.GpuPercent.HasValue() );
    LUMEN_CHECK_EQ( Stats.Load.Bottleneck, EDebugBottleneck::Unknown );
    LUMEN_CHECK_FALSE( Stats.Content.DrawCalls.HasValue() );
}

LUMEN_TEST( DebugSampler, TheLongestWorkLimitsWhenItFillsTheTimeOfAnImage )
{
    LUMEN_CHECK_EQ( FindBottleneck( 60.0, 10ULL, 20ULL, true ), EDebugBottleneck::MainThread );
    LUMEN_CHECK_EQ( FindBottleneck( 10.0, 60ULL, 20ULL, true ), EDebugBottleneck::RenderThread );
    LUMEN_CHECK_EQ( FindBottleneck( 10.0, 20ULL, 60ULL, true ), EDebugBottleneck::Gpu );
    LUMEN_CHECK_EQ( FindBottleneck( 55.0, 58ULL, 61ULL, false ), EDebugBottleneck::Gpu );
    LUMEN_CHECK_EQ( FindBottleneck( 61.0, 58ULL, 55ULL, false ), EDebugBottleneck::MainThread );

    /** 85 % of 62.5 ms is 53.125 ms. */
    LUMEN_CHECK_EQ( FindBottleneck( 1.0, 1ULL, 54ULL, true ), EDebugBottleneck::Gpu );
    LUMEN_CHECK_EQ( FindBottleneck( 1.0, 1ULL, 53ULL, true ), EDebugBottleneck::FrameCap );
    LUMEN_CHECK_EQ( FindBottleneck( 1.0, 1ULL, 53ULL, false ), EDebugBottleneck::Unknown );
}

LUMEN_TEST( DebugSampler, AWorkThatWasNotMeasuredCouldBeTheLimit )
{
    const FDebugSample Previous        = MakePrevious();
    FDebugSample Current               = MakeCurrent();
    Current.bFrameCapped               = true;
    Current.Render->GpuTimedFrameCount = Previous.Render->GpuTimedFrameCount;
    Current.Render->GpuBusyNanoseconds = Previous.Render->GpuBusyNanoseconds;
    const FDebugStats Stats            = MakeStats( Previous, Current );

    LUMEN_CHECK_FALSE( Stats.Load.GpuMilliseconds.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Load.GpuPercent.HasValue() );
    LUMEN_CHECK_EQ( Stats.Load.Bottleneck, EDebugBottleneck::Unknown );
}

LUMEN_TEST( DebugSampler, OverlappingFramesNeverUseMoreThanTheWholeGpu )
{
    const FDebugSample Previous        = MakePrevious();
    FDebugSample Current               = MakeCurrent();
    Current.Render->GpuBusyNanoseconds = Previous.Render->GpuBusyNanoseconds + 4ULL * 80'000'000ULL;
    const FDebugStats Stats            = MakeStats( Previous, Current );

    LUMEN_CHECK_EQ( *Stats.Load.GpuMilliseconds, 80.0 );
    LUMEN_CHECK_EQ( *Stats.Load.GpuPercent, 100.0 );
}

LUMEN_TEST( DebugSampler, ASourceThatDidNotAnswerIsEmptyNotZero )
{
    FDebugSample Previous = MakePrevious();
    FDebugSample Current  = MakeCurrent();
    Current.Resources.Reset();
    Current.Worlds.Reset();
    Current.Render.Reset();
    const FDebugStats Stats = MakeStats( Previous, Current );

    LUMEN_CHECK_FALSE( Stats.Memory.ProcessBytes.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Memory.VideoBytes.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Load.CpuPercent.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Content.Actors.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Content.Proxies.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Content.DrawCalls.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Frame.Width.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Frame.Technique.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Frame.FrameRate.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Health.RejectedProxies.HasValue() );
    LUMEN_CHECK_TRUE( Stats.Frame.TickRate.HasValue() );
}

LUMEN_TEST( DebugSampler, AMemorySizeTheDriverDoesNotTellIsEmptyNotZero )
{
    FDebugSample Current                  = MakeCurrent();
    Current.Render->VideoMemoryTotalBytes = 0ULL;
    const FDebugStats Stats               = MakeStats( MakePrevious(), Current );

    LUMEN_CHECK_EQ( *Stats.Memory.VideoBytes, 500ULL );
    LUMEN_CHECK_FALSE( Stats.Memory.VideoTotalBytes.HasValue() );
}

LUMEN_TEST( DebugSampler, ANewRenderSessionRestartsTheCountersWithoutAnyWrongAverage )
{
    FDebugSample Current                  = MakeCurrent();
    Current.Render->PresentCount          = 5ULL;
    Current.Render->RenderedFrameCount    = 6ULL;
    Current.Render->RenderBusyNanoseconds = 7ULL;
    Current.Render->GpuTimedFrameCount    = 5ULL;
    Current.Render->GpuBusyNanoseconds    = 8ULL;
    Current.Render->DrawCallCount         = 10ULL;
    const FDebugStats Stats               = MakeStats( MakePrevious(), Current );

    LUMEN_CHECK_FALSE( Stats.Load.RenderThreadMilliseconds.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Load.GpuMilliseconds.HasValue() );

    LUMEN_CHECK_FALSE( Stats.Frame.FrameRate.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Frame.FrameMilliseconds.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Content.DrawCalls.HasValue() );
    LUMEN_CHECK_EQ( *Stats.Frame.Width, 2560U );
}

LUMEN_TEST( DebugSampler, AFrozenImageKeepsGettingOlder )
{
    FDebugSample Current         = MakeCurrent();
    Current.Seconds              = 11.75;
    Current.PresentSeconds       = 9.75;
    Current.Render->PresentCount = 32ULL;
    const FDebugStats Stats      = MakeStats( MakePrevious(), Current );

    LUMEN_CHECK_EQ( *Stats.Frame.FrameMilliseconds, 2000.0 );
    LUMEN_CHECK_EQ( *Stats.Frame.WorstFrameMilliseconds, 2000.0 );
    LUMEN_CHECK_EQ( *Stats.Frame.FrameRate, 0.5 );
}

LUMEN_TEST( DebugSampler, ASessionThatPresentsNothingHasNoFrameRate )
{
    FDebugSample Previous         = MakePrevious();
    FDebugSample Current          = MakeCurrent();
    Previous.Render->PresentCount = 0ULL;
    Current.Render->PresentCount  = 0ULL;
    const FDebugStats Stats       = MakeStats( Previous, Current );

    LUMEN_CHECK_FALSE( Stats.Frame.FrameRate.HasValue() );
    LUMEN_CHECK_EQ( *Stats.Content.DrawCalls, 63ULL );
}

LUMEN_TEST( DebugSampler, NoTickBetweenTwoReadingsGivesNoLoopAverage )
{
    const FDebugSample Current = MakeCurrent();
    const FDebugStats Stats    = MakeStats( Current, Current );

    LUMEN_CHECK_FALSE( Stats.Frame.TickRate.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Load.MainThreadMilliseconds.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Load.CpuPercent.HasValue() );
}

} // namespace Lumen

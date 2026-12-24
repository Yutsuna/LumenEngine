/**
 * @file DebugSampler.cpp
 * @brief From two readings of the engine counters to debug statistics.
 */

#include <Debug/DebugSampler.hpp>

/**
 * Private
 */

namespace
{

constexpr Lumen::Float64 MillisecondsPerSecond = 1000.0;

/* */

/** @return How much a counter grew; 0 when it restarted, as a new render session does. */
Lumen::UInt64 GetGrowth ( const Lumen::UInt64 InPrevious, const Lumen::UInt64 InCurrent ) noexcept
{
    return InCurrent > InPrevious ? InCurrent - InPrevious : 0ULL;
}

/* */

/**
 * @brief Time between two presented images, dated by the images and not by the samples: a sample holds too few
 *        slow images for their count alone to be accurate.
 * @return While no image arrives, how long the last one has been on screen, so that a freeze shows. Empty when
 *         nothing was presented, or by another session.
 */
Lumen::TOptional<Lumen::Float64> MeasureFrameSeconds ( const Lumen::Runtime::Internal::FDebugSample &InPrevious,
                                                       const Lumen::Runtime::Internal::FDebugSample &InCurrent ) noexcept
{
    if ( not InPrevious.Render or not InCurrent.Render or InPrevious.Render->PresentCount == 0ULL or
         InCurrent.Render->PresentCount < InPrevious.Render->PresentCount )
    {
        return {};
    }

    const Lumen::UInt64 ImageCount = GetGrowth( InPrevious.Render->PresentCount, InCurrent.Render->PresentCount );
    const Lumen::Float64 FrameSeconds =
        ImageCount > 0ULL ? ( InCurrent.PresentSeconds - InPrevious.PresentSeconds ) / static_cast<Lumen::Float64>( ImageCount )
                          : InCurrent.Seconds - InCurrent.PresentSeconds;
    return FrameSeconds > 0.0 ? Lumen::TOptional<Lumen::Float64>( FrameSeconds ) : Lumen::TOptional<Lumen::Float64>{};
}

/* */

/** @brief What one reading is enough to know. */
void WriteTotals ( const Lumen::Runtime::Internal::FDebugSample &InSample, Lumen::FDebugStats &OutStats ) noexcept
{
    OutStats.Content.Services.Emplace( InSample.Bus.ServiceCount );
    OutStats.Content.Topics.Emplace( InSample.Bus.TopicCount );
    OutStats.Content.Modules.Emplace( InSample.Loop.ModuleCount );
    OutStats.Health.DroppedCommands.Emplace( InSample.Bus.DroppedCommandCount );

    if ( InSample.Resources )
    {
        OutStats.Memory.ProcessBytes.Emplace( InSample.Resources->ProcessBytes );
        OutStats.Memory.SystemTotalBytes.Emplace( InSample.Resources->SystemTotalBytes );
    }
    if ( InSample.Worlds )
    {
        OutStats.Content.Worlds.Emplace( InSample.Worlds->WorldCount );
        OutStats.Content.Actors.Emplace( InSample.Worlds->ActorCount );
        OutStats.Content.Entities.Emplace( InSample.Worlds->EntityCount );
        OutStats.Content.Meshes.Emplace( InSample.Worlds->MeshCount );
    }
    if ( InSample.Render )
    {
        OutStats.Frame.Width.Emplace( InSample.Render->Extent.Width );
        OutStats.Frame.Height.Emplace( InSample.Render->Extent.Height );
        OutStats.Frame.Technique.Emplace( InSample.Render->Technique );
        OutStats.Content.Proxies.Emplace( InSample.Render->ProxyCount );
        OutStats.Health.RejectedProxies.Emplace( InSample.Render->RejectedProxyCount );
        OutStats.Health.RejectedRenderCommands.Emplace( InSample.Render->RejectedCommandCount );
        OutStats.Health.DroppedSnapshots.Emplace( InSample.Render->DroppedSnapshotCount );
    }
}

/* */

void WriteLoopAverages ( const Lumen::Runtime::FRuntimeLoopCounters &InPrevious,
                         const Lumen::Runtime::FRuntimeLoopCounters &InCurrent,
                         Lumen::FDebugStats &OutStats ) noexcept
{
    const Lumen::Float64 TickCount      = static_cast<Lumen::Float64>( GetGrowth( InPrevious.TickCount, InCurrent.TickCount ) );
    const Lumen::Float64 ElapsedSeconds = InCurrent.ElapsedSeconds - InPrevious.ElapsedSeconds;
    if ( TickCount <= 0.0 or ElapsedSeconds <= 0.0 )
    {
        return;
    }

    OutStats.Frame.TickRate.Emplace( TickCount / ElapsedSeconds );
    OutStats.Frame.TickMilliseconds.Emplace( ElapsedSeconds / TickCount * MillisecondsPerSecond );
    OutStats.Frame.WorstTickMilliseconds.Emplace( InCurrent.WorstTickSeconds * MillisecondsPerSecond );
    OutStats.Load.MainThreadMilliseconds.Emplace( ( InCurrent.BusySeconds - InPrevious.BusySeconds ) / TickCount *
                                                  MillisecondsPerSecond );
}

/* */

void WriteProcessorAverage ( const Lumen::Runtime::Internal::FDebugSample &InPrevious,
                             const Lumen::Runtime::Internal::FDebugSample &InCurrent,
                             Lumen::FDebugStats &OutStats ) noexcept
{
    const Lumen::Float64 CoreSeconds =
        ( InCurrent.Seconds - InPrevious.Seconds ) * static_cast<Lumen::Float64>( InCurrent.LogicalCoreCount );
    if ( InPrevious.Resources and InCurrent.Resources and CoreSeconds > 0.0 )
    {
        OutStats.Load.CpuPercent.Emplace( ( InCurrent.Resources->ProcessCpuSeconds - InPrevious.Resources->ProcessCpuSeconds ) /
                                          CoreSeconds * 100.0 );
    }
}

/* */

void WriteRenderAverages ( const Lumen::Runtime::Internal::FDebugSample &InPrevious,
                           const Lumen::Runtime::Internal::FDebugSample &InCurrent,
                           Lumen::FDebugStats &OutStats ) noexcept
{
    if ( const Lumen::TOptional<Lumen::Float64> FrameSeconds = MeasureFrameSeconds( InPrevious, InCurrent ) )
    {
        OutStats.Frame.FrameRate.Emplace( 1.0 / *FrameSeconds );
        OutStats.Frame.FrameMilliseconds.Emplace( *FrameSeconds * MillisecondsPerSecond );
    }

    if ( not InPrevious.Render or not InCurrent.Render )
    {
        return;
    }

    /**
     * INFO: The timeline advances once per image the render thread submits, presented or not.
     */
    const Lumen::UInt64 ImageCount =
        GetGrowth( InPrevious.Render->LastSubmittedTimeline, InCurrent.Render->LastSubmittedTimeline );
    if ( ImageCount > 0ULL )
    {
        const Lumen::UInt64 DrawCount = GetGrowth( InPrevious.Render->DrawCallCount, InCurrent.Render->DrawCallCount );
        OutStats.Content.DrawCalls.Emplace( ( DrawCount + ImageCount / 2ULL ) / ImageCount );
    }
}

} // namespace

/**
 * Public
 */

Lumen::FDebugStats Lumen::Runtime::Internal::MakeDebugStats ( const TOptional<FDebugSample> &InPrevious,
                                                              const FDebugSample &InCurrent ) noexcept
{
    FDebugStats Stats;
    WriteTotals( InCurrent, Stats );
    if ( InPrevious )
    {
        WriteLoopAverages( InPrevious->Loop, InCurrent.Loop, Stats );
        WriteProcessorAverage( *InPrevious, InCurrent, Stats );
        WriteRenderAverages( *InPrevious, InCurrent, Stats );
    }
    return Stats;
}

/**
 * @file DebugSampler.cpp
 * @brief From two readings of the engine counters to debug statistics.
 */

#include <Debug/DebugSampler.hpp>

#include <Maths/Scalar.hpp>
#include <Templates/Array.hpp>
#include <Templates/Pair.hpp>

/**
 * Private
 */

namespace
{

constexpr Lumen::Float64 MillisecondsPerSecond     = 1000.0;
constexpr Lumen::Float64 NanosecondsPerMillisecond = 1.0e6;

/** @brief Part of the time of an image from which a thread or the GPU counts as full. */
constexpr Lumen::Float64 FullLoad = 0.85;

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

/** @brief A frame status writes 0 for what it does not know. */
void WriteKnownBytes ( const Lumen::UInt64 InBytes, Lumen::TOptional<Lumen::UInt64> &OutBytes ) noexcept
{
    if ( InBytes > 0ULL )
    {
        OutBytes.Emplace( InBytes );
    }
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
        WriteKnownBytes( InSample.Render->VideoMemoryBytes, OutStats.Memory.VideoBytes );
        WriteKnownBytes( InSample.Render->VideoMemoryTotalBytes, OutStats.Memory.VideoTotalBytes );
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

/** @brief The work of one image; nothing when none was measured. */
void WriteWorkAverage ( const Lumen::UInt64 InNanoseconds,
                        const Lumen::UInt64 InImageCount,
                        Lumen::TOptional<Lumen::Float64> &OutMilliseconds ) noexcept
{
    if ( InImageCount > 0ULL )
    {
        OutMilliseconds.Emplace( static_cast<Lumen::Float64>( InNanoseconds ) / static_cast<Lumen::Float64>( InImageCount ) /
                                 NanosecondsPerMillisecond );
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
        OutStats.Frame.WorstFrameMilliseconds.Emplace( Lumen::Maths::Max( InCurrent.WorstPresentSeconds, *FrameSeconds ) *
                                                       MillisecondsPerSecond );
    }

    if ( not InPrevious.Render or not InCurrent.Render )
    {
        return;
    }

    const Lumen::UInt64 ImageCount = GetGrowth( InPrevious.Render->RenderedFrameCount, InCurrent.Render->RenderedFrameCount );
    if ( ImageCount > 0ULL )
    {
        const Lumen::UInt64 DrawCount = GetGrowth( InPrevious.Render->DrawCallCount, InCurrent.Render->DrawCallCount );
        OutStats.Content.DrawCalls.Emplace( ( DrawCount + ImageCount / 2ULL ) / ImageCount );
    }
    WriteWorkAverage( GetGrowth( InPrevious.Render->RenderBusyNanoseconds, InCurrent.Render->RenderBusyNanoseconds ), ImageCount,
                      OutStats.Load.RenderThreadMilliseconds );
    WriteWorkAverage( GetGrowth( InPrevious.Render->GpuBusyNanoseconds, InCurrent.Render->GpuBusyNanoseconds ),
                      GetGrowth( InPrevious.Render->GpuTimedFrameCount, InCurrent.Render->GpuTimedFrameCount ),
                      OutStats.Load.GpuMilliseconds );

    /**
     * INFO: A share of the time of one image, not of the sample: a sample holds too few slow images to be exact.
     */
    if ( OutStats.Load.GpuMilliseconds and OutStats.Frame.FrameMilliseconds )
    {
        const Lumen::Float64 Share = *OutStats.Load.GpuMilliseconds / *OutStats.Frame.FrameMilliseconds;
        OutStats.Load.GpuPercent.Emplace( Lumen::Maths::Min( Share, 1.0 ) * 100.0 );
    }
}

/* */

/**
 * @brief The longest work of an image, when it fills the time of that image. When none does, images wait for a cap.
 * @return Unknown as well when one of the three works was not measured: it could be the longest.
 */
Lumen::EDebugBottleneck FindBottleneck ( const Lumen::FDebugStats &InStats, const Lumen::Bool bInFrameCapped ) noexcept
{
    const Lumen::FDebugLoadStats &Load = InStats.Load;
    if ( not InStats.Frame.FrameMilliseconds or not Load.MainThreadMilliseconds or not Load.RenderThreadMilliseconds or
         not Load.GpuMilliseconds )
    {
        return Lumen::EDebugBottleneck::Unknown;
    }

    const Lumen::TArray<Lumen::TPair<Lumen::EDebugBottleneck, Lumen::Float64>, 3> Works = { {
        { Lumen::EDebugBottleneck::MainThread, *Load.MainThreadMilliseconds },
        { Lumen::EDebugBottleneck::RenderThread, *Load.RenderThreadMilliseconds },
        { Lumen::EDebugBottleneck::Gpu, *Load.GpuMilliseconds },
    } };
    Lumen::EDebugBottleneck Bottleneck = bInFrameCapped ? Lumen::EDebugBottleneck::FrameCap : Lumen::EDebugBottleneck::Unknown;
    Lumen::Float64 LongestWork         = *InStats.Frame.FrameMilliseconds * FullLoad;
    for ( const auto &[Kind, Milliseconds] : Works )
    {
        if ( Milliseconds >= LongestWork )
        {
            Bottleneck  = Kind;
            LongestWork = Milliseconds;
        }
    }
    return Bottleneck;
}

} // namespace

/**
 * Public
 */

Lumen::Bool Lumen::Runtime::Internal::FDebugReader::IsDue ( const Float64 InSeconds, const Float64 InPeriod ) const noexcept
{
    return not LastSample or InSeconds - LastSample->Seconds >= InPeriod;
}

/* */

void Lumen::Runtime::Internal::FDebugReader::KeepWorst ( const Float64 InTickSeconds, const UInt64 InPresentNanoseconds ) noexcept
{
    WorstTickSeconds        = Maths::Max( WorstTickSeconds, InTickSeconds );
    WorstPresentNanoseconds = Maths::Max( WorstPresentNanoseconds, InPresentNanoseconds );
}

/* */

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
        Stats.Load.Bottleneck = FindBottleneck( Stats, InCurrent.bFrameCapped );
    }
    return Stats;
}

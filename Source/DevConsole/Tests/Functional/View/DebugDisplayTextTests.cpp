/**
 * @file DebugDisplayTextTests.cpp
 * @brief The exact lines of each level, what is left out and what stands out.
 */

#include <Tests/UnitTest.hpp>

#include <View/DebugDisplayText.hpp>

#include <type_traits>

namespace Lumen
{

namespace
{

    using ESeverity = DevConsole::EDebugDisplaySeverity;

    inline constexpr UInt64 Megabyte = 1024ULL * 1024ULL;
    inline constexpr UInt64 Gigabyte = 1024ULL * Megabyte;

    template <typename TValue> void Set ( TOptional<TValue> &OutStat, const std::type_identity_t<TValue> InValue ) noexcept
    {
        OutStat.Emplace( InValue );
    }

    /** @brief An engine that runs well, with a window. */
    [[nodiscard]] FDebugStats MakeStats () noexcept
    {
        FDebugStats Stats;
        Set( Stats.Frame.Width, 2560U );
        Set( Stats.Frame.Height, 1440U );
        Set( Stats.Frame.Technique, ERenderTechnique::PathTracing );
        Set( Stats.Frame.FrameRate, 143.81 );
        Set( Stats.Frame.FrameMilliseconds, 6.954 );
        Set( Stats.Frame.WorstFrameMilliseconds, 9.1 );
        Set( Stats.Frame.TickRate, 412.3 );
        Set( Stats.Frame.TickMilliseconds, 2.425 );
        Set( Stats.Load.MainThreadMilliseconds, 2.41 );
        Set( Stats.Load.RenderThreadMilliseconds, 1.38 );
        Set( Stats.Load.GpuMilliseconds, 6.33 );
        Set( Stats.Load.CpuPercent, 23.4 );
        Set( Stats.Load.GpuPercent, 91.02 );
        Stats.Load.Bottleneck = EDebugBottleneck::Gpu;
        Set( Stats.Memory.ProcessBytes, 819ULL * Megabyte );
        Set( Stats.Memory.SystemTotalBytes, 32ULL * Gigabyte );
        Set( Stats.Memory.VideoBytes, 1434ULL * Megabyte );
        Set( Stats.Memory.VideoTotalBytes, 12ULL * Gigabyte );
        Set( Stats.Content.Worlds, 1ULL );
        Set( Stats.Content.Actors, 87ULL );
        Set( Stats.Content.Entities, 64ULL );
        Set( Stats.Content.Meshes, 61ULL );
        Set( Stats.Content.DrawCalls, 63ULL );
        Set( Stats.Content.Proxies, 61ULL );
        Set( Stats.Content.Services, 14ULL );
        Set( Stats.Content.Topics, 61ULL );
        Set( Stats.Content.Modules, 17ULL );
        Set( Stats.Health.DroppedCommands, 0ULL );
        Set( Stats.Health.RejectedProxies, 0ULL );
        Set( Stats.Health.RejectedRenderCommands, 0ULL );
        Set( Stats.Health.DroppedSnapshots, 5120ULL );
        return Stats;
    }

    /** @brief Checks the text of every line, in order. */
    void CheckLines ( const TVector<DevConsole::FDebugDisplayLine> &InLines, const TVector<FString> &InExpected )
    {
        LUMEN_CHECK_EQ( InLines.size(), InExpected.size() );
        for ( USize Index = 0ULL; Index < InLines.size(); ++Index )
        {
            LUMEN_CHECK_EQ( InLines[Index].Text, InExpected[Index] );
        }
    }

    /** @brief The severity of the only line that starts with InPrefix. */
    [[nodiscard]] ESeverity FindSeverity ( const TVector<DevConsole::FDebugDisplayLine> &InLines, const FStringView InPrefix )
    {
        for ( const DevConsole::FDebugDisplayLine &Line : InLines )
        {
            if ( Line.Text.starts_with( InPrefix ) )
            {
                return Line.Severity;
            }
        }
        LUMEN_CHECK_MSG( false, "No line starts with the prefix" );
        return ESeverity::Normal;
    }

} // namespace

LUMEN_TEST( DebugDisplayText, EachLevelAddsItsLinesToThePreviousOnes )
{
    const FDebugStats Stats = MakeStats();
    TVector<FString> Expected;
    CheckLines( DevConsole::MakeDebugDisplayLines( Stats, 0U, {} ), Expected );

    Expected = { "2560x1440 | PathTracing", "FPS 143.8 | 6.95 ms | worst 9.10 ms", "Tick 412 Hz | 2.42 ms" };
    CheckLines( DevConsole::MakeDebugDisplayLines( Stats, 1U, {} ), Expected );

    Expected.insert( Expected.end(), { "Main 2.4 ms | Render 1.4 ms | GPU 6.3 ms", "CPU 23 % | GPU 91 %", "Limited by GPU" } );
    CheckLines( DevConsole::MakeDebugDisplayLines( Stats, 2U, {} ), Expected );

    Expected.insert( Expected.end(), { "RAM 0.8 / 32.0 GB", "VRAM 1.4 / 12.0 GB" } );
    CheckLines( DevConsole::MakeDebugDisplayLines( Stats, 3U, {} ), Expected );

    Expected.insert( Expected.end(),
                     { "Worlds 1 | Actors 87 | Entities 64 | Meshes 61", "Draws 63/frame | Proxies 61",
                       "Services 14 | Topics 61 | Modules 17", "Lost: commands 0 | proxies 0 | render requests 0" } );
    const TVector<DevConsole::FDebugDisplayLine> Last = DevConsole::MakeDebugDisplayLines( Stats, MaxDebugDisplayLevel, {} );
    CheckLines( Last, Expected );
    for ( const DevConsole::FDebugDisplayLine &Line : Last )
    {
        LUMEN_CHECK_TRUE( Line.Severity == ESeverity::Normal );
    }
}

LUMEN_TEST( DebugDisplayText, AMissingValueLeavesNoTrace )
{
    CheckLines( DevConsole::MakeDebugDisplayLines( {}, MaxDebugDisplayLevel, {} ), {} );

    FDebugStats Stats = MakeStats();
    Stats.Frame.Height.Reset();
    Stats.Frame.FrameRate.Reset();
    Stats.Frame.FrameMilliseconds.Reset();
    Stats.Frame.TickMilliseconds.Reset();
    Stats.Load.GpuMilliseconds.Reset();
    Stats.Load.CpuPercent.Reset();
    Stats.Load.GpuPercent.Reset();
    Stats.Load.Bottleneck = EDebugBottleneck::Unknown;
    Stats.Memory.SystemTotalBytes.Reset();
    Stats.Memory.VideoTotalBytes.Reset();
    Stats.Content.DrawCalls.Reset();
    Stats.Health.RejectedProxies.Reset();
    Stats.Health.RejectedRenderCommands.Reset();
    CheckLines( DevConsole::MakeDebugDisplayLines( Stats, MaxDebugDisplayLevel, {} ),
                { "PathTracing", "worst 9.10 ms", "Tick 412 Hz", "Main 2.4 ms | Render 1.4 ms", "RAM 0.8 GB", "VRAM 1.4 GB",
                  "Worlds 1 | Actors 87 | Entities 64 | Meshes 61", "Proxies 61", "Services 14 | Topics 61 | Modules 17",
                  "Lost: commands 0" } );
}

LUMEN_TEST( DebugDisplayText, AnImageTwiceAsLongAsTheOthersStandsOut )
{
    FDebugStats Stats = MakeStats();
    Set( Stats.Frame.FrameMilliseconds, 8.0 );

    const auto GetSeverity = [&Stats] ( const Float64 InWorstMilliseconds )
    {
        Set( Stats.Frame.WorstFrameMilliseconds, InWorstMilliseconds );
        return FindSeverity( DevConsole::MakeDebugDisplayLines( Stats, 1U, {} ), "FPS" );
    };
    LUMEN_CHECK_TRUE( GetSeverity( 16.0 ) == ESeverity::Normal );
    LUMEN_CHECK_TRUE( GetSeverity( 16.1 ) == ESeverity::Warning );
}

LUMEN_TEST( DebugDisplayText, TheLimitIsNamedOnlyWhenItIsKnown )
{
    FDebugStats Stats;
    const auto CheckLimit = [&Stats] ( const EDebugBottleneck InBottleneck, const TVector<FString> &InExpected )
    {
        Stats.Load.Bottleneck = InBottleneck;
        CheckLines( DevConsole::MakeDebugDisplayLines( Stats, 2U, {} ), InExpected );
    };
    CheckLimit( EDebugBottleneck::Unknown, {} );
    CheckLimit( EDebugBottleneck::FrameCap, { "Limited by frame cap" } );
    CheckLimit( EDebugBottleneck::MainThread, { "Limited by main thread" } );
    CheckLimit( EDebugBottleneck::RenderThread, { "Limited by render thread" } );
    CheckLimit( EDebugBottleneck::Gpu, { "Limited by GPU" } );
}

LUMEN_TEST( DebugDisplayText, MemoryStandsOutFromEightyFivePercentThenFromNinetyFive )
{
    FDebugStats Stats = MakeStats();
    Set( Stats.Memory.SystemTotalBytes, 100ULL * Gigabyte );

    const auto GetSeverity = [&Stats] ( const UInt64 InGigabytes )
    {
        Set( Stats.Memory.ProcessBytes, InGigabytes * Gigabyte );
        return FindSeverity( DevConsole::MakeDebugDisplayLines( Stats, 3U, {} ), "RAM" );
    };
    LUMEN_CHECK_TRUE( GetSeverity( 84ULL ) == ESeverity::Normal );
    LUMEN_CHECK_TRUE( GetSeverity( 86ULL ) == ESeverity::Warning );
    LUMEN_CHECK_TRUE( GetSeverity( 94ULL ) == ESeverity::Warning );
    LUMEN_CHECK_TRUE( GetSeverity( 96ULL ) == ESeverity::Critical );
}

LUMEN_TEST( DebugDisplayText, AnyLossIsCriticalButASkippedSnapshotIsNot )
{
    FDebugStats Commands = MakeStats();
    Set( Commands.Health.DroppedCommands, 1ULL );
    FDebugStats Proxies = MakeStats();
    Set( Proxies.Health.RejectedProxies, 1ULL );
    FDebugStats Requests = MakeStats();
    Set( Requests.Health.RejectedRenderCommands, 1ULL );

    const FDebugStats Healthy = MakeStats();
    LUMEN_CHECK_TRUE( *Healthy.Health.DroppedSnapshots > 0ULL );
    LUMEN_CHECK_TRUE( FindSeverity( DevConsole::MakeDebugDisplayLines( Healthy, 4U, {} ), "Lost" ) == ESeverity::Normal );
    LUMEN_CHECK_TRUE( FindSeverity( DevConsole::MakeDebugDisplayLines( Commands, 4U, {} ), "Lost" ) == ESeverity::Critical );
    LUMEN_CHECK_TRUE( FindSeverity( DevConsole::MakeDebugDisplayLines( Proxies, 4U, {} ), "Lost" ) == ESeverity::Critical );
    LUMEN_CHECK_TRUE( FindSeverity( DevConsole::MakeDebugDisplayLines( Requests, 4U, {} ), "Lost" ) == ESeverity::Critical );
}

LUMEN_TEST( DebugDisplayText, NamedStatisticsComeLastWithTheUnitOfTheirName )
{
    Script::FValue Named = Script::FValue::MakeObject();
    Named.Append( "Frame.FrameRate", Script::FValue::MakeFloat( 143.812 ) );
    Named.Append( "Frame.WorstTickMilliseconds", Script::FValue::MakeFloat( 9.1 ) );
    Named.Append( "Load.CpuPercent", Script::FValue::MakeFloat( 23.4 ) );
    Named.Append( "Load.GpuPercent", Script::FValue::MakeNull() );
    Named.Append( "Memory.ProcessBytes", Script::FValue::MakeInteger( 819ULL * Megabyte, false ) );
    Named.Append( "Content.Actors", Script::FValue::MakeInteger( 87ULL, false ) );
    Named.Append( "Frame.Technique", Script::FValue::MakeString( "PathTracing" ) );

    CheckLines( DevConsole::MakeDebugDisplayLines( MakeStats(), 1U, Named ),
                { "2560x1440 | PathTracing", "FPS 143.8 | 6.95 ms | worst 9.10 ms", "Tick 412 Hz | 2.42 ms",
                  "Frame.FrameRate 143.81", "Frame.WorstTickMilliseconds 9.10 ms", "Load.CpuPercent 23.40 %",
                  "Memory.ProcessBytes 819.00 MB", "Content.Actors 87", "Frame.Technique PathTracing" } );
}

} // namespace Lumen

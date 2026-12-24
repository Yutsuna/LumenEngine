/**
 * @file DebugDisplayText.cpp
 * @brief Debug display wording.
 */

#include <View/DebugDisplayText.hpp>

#include <Algo/ForEach.hpp>

#include <Console/ConsoleFormat.hpp>

#include <Meta/Reflection.hpp>

#include <String/StringUtils.hpp>
#include <String/StringView.hpp>

#include <Templates/Array.hpp>
#include <Templates/Optional.hpp>

#include <format>

/**
 * Private
 */

namespace
{

inline constexpr Lumen::FStringView Separator = " | ";

inline constexpr Lumen::Float64 BytesPerMegabyte = 1024.0 * 1024.0;
inline constexpr Lumen::Float64 BytesPerGigabyte = 1024.0 * BytesPerMegabyte;

/** @brief How many times longer than the others an image has to be to show as a stutter. */
inline constexpr Lumen::Float64 StutterRatio = 2.0;

/** @brief The part of a capacity from which its use is worth a look, then is a problem. */
inline constexpr Lumen::Float64 WarningUse  = 0.85;
inline constexpr Lumen::Float64 CriticalUse = 0.95;

/* */

/**
 * @struct FStatUnit
 * @brief The unit the name of a statistic ends with, and how the display writes it.
 */
struct FStatUnit final
{
    Lumen::FStringView Suffix;
    Lumen::Float64 Scale = 1.0;
    Lumen::FStringView Symbol;
};

inline constexpr Lumen::TArray<FStatUnit, 3> StatUnits = { {
    { .Suffix = "Milliseconds", .Scale = 1.0, .Symbol = " ms" },
    { .Suffix = "Percent", .Scale = 1.0, .Symbol = " %" },
    { .Suffix = "Bytes", .Scale = 1.0 / BytesPerMegabyte, .Symbol = " MB" },
} };

/* */

/** @brief Adds InValue to a line, written as InFormat; nothing when there is none. */
template <typename TValue>
void AppendStat ( Lumen::FString &InOutLine,
                  const Lumen::TOptional<TValue> &InValue,
                  const std::format_string<const TValue &> InFormat ) noexcept
{
    if ( InValue )
    {
        Lumen::AppendSeparated( InOutLine, std::format( InFormat, *InValue ), Separator );
    }
}

/* */

void AppendDisplayLine (
    Lumen::TVector<Lumen::DevConsole::FDebugDisplayLine> &InOutLines,
    Lumen::FString InText,
    const Lumen::DevConsole::EDebugDisplaySeverity InSeverity = Lumen::DevConsole::EDebugDisplaySeverity::Normal ) noexcept
{
    if ( not InText.empty() )
    {
        InOutLines.push_back( { .Text = std::move( InText ), .Severity = InSeverity } );
    }
}

/* */

void AppendFrameLines ( const Lumen::FDebugFrameStats &InFrame,
                        Lumen::TVector<Lumen::DevConsole::FDebugDisplayLine> &InOutLines ) noexcept
{
    Lumen::FString Output;
    if ( InFrame.Width and InFrame.Height )
    {
        Output = std::format( "{}x{}", *InFrame.Width, *InFrame.Height );
    }
    if ( InFrame.Technique )
    {
        Lumen::AppendSeparated( Output, Lumen::Meta::EnumName( *InFrame.Technique ), Separator );
    }
    AppendDisplayLine( InOutLines, std::move( Output ) );

    Lumen::FString Images;
    AppendStat( Images, InFrame.FrameRate, "FPS {:.1f}" );
    AppendStat( Images, InFrame.FrameMilliseconds, "{:.2f} ms" );
    AppendStat( Images, InFrame.WorstFrameMilliseconds, "worst {:.2f} ms" );
    const Lumen::Bool bStutters = InFrame.FrameMilliseconds and InFrame.WorstFrameMilliseconds and
                                  *InFrame.WorstFrameMilliseconds > *InFrame.FrameMilliseconds * StutterRatio;
    AppendDisplayLine( InOutLines, std::move( Images ),
                       bStutters ? Lumen::DevConsole::EDebugDisplaySeverity::Warning
                                 : Lumen::DevConsole::EDebugDisplaySeverity::Normal );

    Lumen::FString Ticks;
    AppendStat( Ticks, InFrame.TickRate, "Tick {:.0f} Hz" );
    AppendStat( Ticks, InFrame.TickMilliseconds, "{:.2f} ms" );
    AppendDisplayLine( InOutLines, std::move( Ticks ) );
}

/* */

/** @return Empty when nothing is known to limit. */
Lumen::FStringView DescribeBottleneck ( const Lumen::EDebugBottleneck InBottleneck ) noexcept
{
    switch ( InBottleneck )
    {
    case Lumen::EDebugBottleneck::FrameCap:
        return "Limited by frame cap";
    case Lumen::EDebugBottleneck::MainThread:
        return "Limited by main thread";
    case Lumen::EDebugBottleneck::RenderThread:
        return "Limited by render thread";
    case Lumen::EDebugBottleneck::Gpu:
        return "Limited by GPU";
    case Lumen::EDebugBottleneck::Unknown:
        break;
    }
    return {};
}

/* */

void AppendLoadLines ( const Lumen::FDebugLoadStats &InLoad,
                       Lumen::TVector<Lumen::DevConsole::FDebugDisplayLine> &InOutLines ) noexcept
{
    Lumen::FString Threads;
    AppendStat( Threads, InLoad.MainThreadMilliseconds, "Main {:.1f} ms" );
    AppendStat( Threads, InLoad.RenderThreadMilliseconds, "Render {:.1f} ms" );
    AppendStat( Threads, InLoad.GpuMilliseconds, "GPU {:.1f} ms" );
    AppendDisplayLine( InOutLines, std::move( Threads ) );

    Lumen::FString Processors;
    AppendStat( Processors, InLoad.CpuPercent, "CPU {:.0f} %" );
    AppendStat( Processors, InLoad.GpuPercent, "GPU {:.0f} %" );
    AppendDisplayLine( InOutLines, std::move( Processors ) );

    AppendDisplayLine( InOutLines, Lumen::FString( DescribeBottleneck( InLoad.Bottleneck ) ) );
}

/* */

/** @brief "RAM 0.8 / 32.0 GB": what is used of a capacity, which decides how serious the line is. */
void AppendCapacityLine ( const Lumen::FStringView InLabel,
                          const Lumen::TOptional<Lumen::UInt64> &InUsed,
                          const Lumen::TOptional<Lumen::UInt64> &InTotal,
                          Lumen::TVector<Lumen::DevConsole::FDebugDisplayLine> &InOutLines ) noexcept
{
    if ( not InUsed )
    {
        return;
    }

    const Lumen::Float64 Used  = static_cast<Lumen::Float64>( *InUsed ) / BytesPerGigabyte;
    const Lumen::Float64 Total = static_cast<Lumen::Float64>( InTotal.ValueOr( 0ULL ) ) / BytesPerGigabyte;
    if ( Total <= 0.0 )
    {
        AppendDisplayLine( InOutLines, std::format( "{} {:.1f} GB", InLabel, Used ) );
        return;
    }

    const Lumen::Float64 Use = Used / Total;
    AppendDisplayLine( InOutLines, std::format( "{} {:.1f} / {:.1f} GB", InLabel, Used, Total ),
                       Use >= CriticalUse  ? Lumen::DevConsole::EDebugDisplaySeverity::Critical
                       : Use >= WarningUse ? Lumen::DevConsole::EDebugDisplaySeverity::Warning
                                           : Lumen::DevConsole::EDebugDisplaySeverity::Normal );
}

/* */

void AppendContentLines ( const Lumen::FDebugContentStats &InContent,
                          Lumen::TVector<Lumen::DevConsole::FDebugDisplayLine> &InOutLines ) noexcept
{
    Lumen::FString Scene;
    AppendStat( Scene, InContent.Worlds, "Worlds {}" );
    AppendStat( Scene, InContent.Actors, "Actors {}" );
    AppendStat( Scene, InContent.Entities, "Entities {}" );
    AppendStat( Scene, InContent.Meshes, "Meshes {}" );
    AppendDisplayLine( InOutLines, std::move( Scene ) );

    Lumen::FString Rendering;
    AppendStat( Rendering, InContent.DrawCalls, "Draws {}/frame" );
    AppendStat( Rendering, InContent.Proxies, "Proxies {}" );
    AppendDisplayLine( InOutLines, std::move( Rendering ) );

    Lumen::FString Engine;
    AppendStat( Engine, InContent.Services, "Services {}" );
    AppendStat( Engine, InContent.Topics, "Topics {}" );
    AppendStat( Engine, InContent.Modules, "Modules {}" );
    AppendDisplayLine( InOutLines, std::move( Engine ) );
}

/* */

/** @brief What should always be 0. DroppedSnapshots is not there: it is normal when the loop outruns the screen. */
void AppendHealthLine ( const Lumen::FDebugHealthStats &InHealth,
                        Lumen::TVector<Lumen::DevConsole::FDebugDisplayLine> &InOutLines ) noexcept
{
    Lumen::FString Losses;
    AppendStat( Losses, InHealth.DroppedCommands, "commands {}" );
    AppendStat( Losses, InHealth.RejectedProxies, "proxies {}" );
    AppendStat( Losses, InHealth.RejectedRenderCommands, "render requests {}" );
    if ( Losses.empty() )
    {
        return;
    }

    const Lumen::Bool bLost = InHealth.DroppedCommands.ValueOr( 0ULL ) > 0ULL or
                              InHealth.RejectedProxies.ValueOr( 0ULL ) > 0ULL or
                              InHealth.RejectedRenderCommands.ValueOr( 0ULL ) > 0ULL;
    AppendDisplayLine( InOutLines, "Lost: " + Losses,
                       bLost ? Lumen::DevConsole::EDebugDisplaySeverity::Critical
                             : Lumen::DevConsole::EDebugDisplaySeverity::Normal );
}

/* */

/** @return Empty for anything but a number. */
Lumen::TOptional<Lumen::Float64> ReadNumber ( const Lumen::Script::FValue &InValue ) noexcept
{
    if ( InValue.Kind == Lumen::Parser::EValueKind::Float )
    {
        return Lumen::TOptional<Lumen::Float64>( InValue.Real );
    }
    if ( InValue.Kind == Lumen::Parser::EValueKind::Integer )
    {
        const Lumen::Float64 Magnitude = static_cast<Lumen::Float64>( InValue.Magnitude );
        return Lumen::TOptional<Lumen::Float64>( InValue.bNegative ? -Magnitude : Magnitude );
    }
    return {};
}

/* */

/** @brief A statistic nobody laid out by hand: its name says its unit. */
Lumen::FString FormatNamedStat ( const Lumen::FStringView InName, const Lumen::Script::FValue &InValue ) noexcept
{
    const Lumen::TOptional<Lumen::Float64> Number = ReadNumber( InValue );
    const FStatUnit *const Unit =
        Lumen::Algo::ForEachUntil( StatUnits, [InName] ( const FStatUnit &InUnit ) noexcept -> Lumen::Bool
    {
        return InName.ends_with( InUnit.Suffix );
    } );
    if ( Number and Unit != nullptr )
    {
        return std::format( "{} {:.2f}{}", InName, *Number * Unit->Scale, Unit->Symbol );
    }
    if ( InValue.Kind == Lumen::Parser::EValueKind::Float )
    {
        return std::format( "{} {:.2f}", InName, InValue.Real );
    }
    return std::format( "{} {}", InName, Lumen::DevConsole::FormatConsoleValue( InValue ) );
}

/* */

void AppendNamedLines ( const Lumen::Script::FValue &InNamed,
                        Lumen::TVector<Lumen::DevConsole::FDebugDisplayLine> &InOutLines ) noexcept
{
    for ( Lumen::USize Index = 0ULL; Index < InNamed.Keys.size(); ++Index )
    {
        if ( InNamed.Items[Index].Kind != Lumen::Parser::EValueKind::Null )
        {
            AppendDisplayLine( InOutLines, FormatNamedStat( InNamed.Keys[Index], InNamed.Items[Index] ) );
        }
    }
}

} // namespace

/**
 * Public
 */

Lumen::TVector<Lumen::DevConsole::FDebugDisplayLine> Lumen::DevConsole::MakeDebugDisplayLines (
    const FDebugStats &InStats, const UInt32 InLevel, const Script::FValue &InNamed ) noexcept
{
    TVector<FDebugDisplayLine> Lines;
    if ( InLevel >= 1U )
    {
        AppendFrameLines( InStats.Frame, Lines );
    }
    if ( InLevel >= 2U )
    {
        AppendLoadLines( InStats.Load, Lines );
    }
    if ( InLevel >= 3U )
    {
        AppendCapacityLine( "RAM", InStats.Memory.ProcessBytes, InStats.Memory.SystemTotalBytes, Lines );
        AppendCapacityLine( "VRAM", InStats.Memory.VideoBytes, InStats.Memory.VideoTotalBytes, Lines );
    }
    if ( InLevel >= 4U )
    {
        AppendContentLines( InStats.Content, Lines );
        AppendHealthLine( InStats.Health, Lines );
    }
    AppendNamedLines( InNamed, Lines );
    return Lines;
}

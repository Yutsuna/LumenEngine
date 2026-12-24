/**
 * @file DebugService.hpp
 * @brief Debug statistics contract: what the engine measures of itself, what modules add to it, the level a view
 *        displays, and captures to a file.
 * @details A value with no source is empty (nil in Lua), never a false zero. Averages cover the last
 *          DebugConfig.SamplePeriod and are empty until a first one is over.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineBus.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

#include <Script/ScriptError.hpp>
#include <Script/ScriptValue.hpp>

#include <Services/ServiceOwner.hpp>

#include <String/String.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

/** @brief Last level of Debug.DisplayInfo; each one adds to the previous, 0 hides the display. */
inline constexpr UInt32 MaxDebugDisplayLevel = 4U;

/** @brief Statistics Debug.SetStat holds at most, for every module together. */
inline constexpr USize MaxDebugCustomStats = 256ULL;

/** @brief Longest capture, and most samples it keeps. */
inline constexpr Float64 MaxDebugCaptureSeconds = 600.0;
inline constexpr USize MaxDebugCaptureSamples   = 6000ULL;

/**
 * @enum EDebugBottleneck
 * @brief What keeps images from coming faster.
 */
enum class EDebugBottleneck : UInt8
{
    Unknown,  /**< Nothing measured fills the time of an image, or something could not be measured. */
    FrameCap, /**< Everything has time left: RenderingConfig.MaxFrameRate or the screen sets the pace. */
    MainThread,
    RenderThread,
    Gpu,
};

/**
 * @struct FDebugFrameStats
 * @brief Is it smooth? What reaches the screen (Frame…), and how fast the engine loop turns (Tick…).
 */
struct FDebugFrameStats final
{
    TOptional<UInt32> Width;
    TOptional<UInt32> Height;
    TOptional<ERenderTechnique> Technique;
    TOptional<Float64> FrameRate;              /**< Presented images per second. */
    TOptional<Float64> FrameMilliseconds;      /**< Between two images; grows while none arrives. */
    TOptional<Float64> WorstFrameMilliseconds; /**< The longest of them. */
    TOptional<Float64> TickRate;               /**< Loop ticks per second. */
    TOptional<Float64> TickMilliseconds;
    TOptional<Float64> WorstTickMilliseconds;
};

/**
 * @struct FDebugLoadStats
 * @brief What works, and how much.
 */
struct FDebugLoadStats final
{
    TOptional<Float64> MainThreadMilliseconds;   /**< One tick, without the wait of the frame limiter. */
    TOptional<Float64> RenderThreadMilliseconds; /**< One image, without the waits for the GPU and the screen. */
    TOptional<Float64> GpuMilliseconds;          /**< One image; empty on a GPU without timestamps. */
    TOptional<Float64> CpuPercent;               /**< This process, 100 being every logical core. */
    TOptional<Float64> GpuPercent;               /**< This renderer: GpuMilliseconds in FrameMilliseconds. */
    EDebugBottleneck Bottleneck = EDebugBottleneck::Unknown;
};

/**
 * @struct FDebugMemoryStats
 * @brief What fills up, and the capacity it compares to.
 */
struct FDebugMemoryStats final
{
    TOptional<UInt64> ProcessBytes;     /**< Physical memory of this process. */
    TOptional<UInt64> SystemTotalBytes; /**< Physical memory of the machine. */
    TOptional<UInt64> VideoBytes;       /**< Buffers and textures of the renderer on the GPU. */
    TOptional<UInt64> VideoTotalBytes;  /**< Memory of the GPU; empty when its driver does not tell. */
};

/**
 * @struct FDebugContentStats
 * @brief What the engine holds.
 */
struct FDebugContentStats final
{
    TOptional<UInt64> Worlds;
    TOptional<UInt64> Actors;    /**< Every actor of the open worlds. */
    TOptional<UInt64> Entities;  /**< Actors with a position. */
    TOptional<UInt64> Meshes;    /**< Meshes attached to an actor. */
    TOptional<UInt64> DrawCalls; /**< Per image, dispatches of the path tracer included. */
    TOptional<UInt64> Proxies;   /**< Meshes the renderer knows. */
    TOptional<UInt64> Services;  /**< Topic prefixes of the bus: "World", "Renderer"… */
    TOptional<UInt64> Topics;    /**< Live topics of the bus. */
    TOptional<UInt64> Modules;   /**< Running modules. */
};

/**
 * @struct FDebugHealthStats
 * @brief What the engine loses. Anything but 0 deserves a look, DroppedSnapshots excepted.
 */
struct FDebugHealthStats final
{
    TOptional<UInt64> DroppedCommands;        /**< Bus commands nobody received. */
    TOptional<UInt64> RejectedProxies;        /**< Meshes missing from the last image. */
    TOptional<UInt64> RejectedRenderCommands; /**< Refused by a full render queue, in this session. */
    TOptional<UInt64> DroppedSnapshots;       /**< Never drawn: normal when the loop outruns the screen. */
};

/**
 * @struct FDebugStats
 * @brief Everything, by section. A field is a statistic: its dotted path is its name ("Frame.FrameRate").
 */
struct FDebugStats final
{
    FDebugFrameStats Frame;
    FDebugLoadStats Load;
    FDebugMemoryStats Memory;
    FDebugContentStats Content;
    FDebugHealthStats Health;

    /** What Debug.SetStat publishes: "Custom.<Module>.<Name>", so "Custom.Mod.<Mod>.<Name>" for a mod. */
    Script::FValue Custom = Script::FValue::MakeObject();
};

/**
 * @struct FDebugStatsQuery
 * @brief Payload of Debug.GetStats.
 */
struct FDebugStatsQuery final
{
    /* */
};

/**
 * @struct FDebugStatsFilter
 * @brief Payload of Debug.FindStats: case-sensitive names, `*` and `?` allowed. Everything by default.
 */
struct FDebugStatsFilter final
{
    TVector<FString> Names{ "*" };
};

/**
 * @struct FDebugDisplay
 * @brief What a view displays: a level, and statistics to add to it.
 */
struct FDebugDisplay final
{
    UInt32 Level = 0U;      /**< 0 hides the display, up to MaxDebugDisplayLevel. */
    TVector<FString> Names; /**< Same patterns as FDebugStatsFilter. */
};

/**
 * @struct FDebugCustomStat
 * @brief Payload of Debug.SetStat.
 */
struct FDebugCustomStat final
{
    FString Name;         /**< Letters, digits, '_' and '-'. Ending with a unit ("LoadMilliseconds"), it is displayed with it. */
    Script::FValue Value; /**< A finite number; Null when there is none now. */
};

/**
 * @struct FDebugCaptureRequest
 * @brief Payload of Debug.StartCapture.
 */
struct FDebugCaptureRequest final
{
    FString Name;                             /**< Letters, digits, '_' and '-': the name of the file. */
    Float64 Seconds = MaxDebugCaptureSeconds; /**< The capture ends by itself with the first sample after that. */
    TOptional<Float64> Period{};              /**< Seconds each sample covers; DebugConfig.SamplePeriod by default. */
    TVector<FString> Names{ "*" };            /**< Same patterns as FDebugStatsFilter. */
};

/**
 * @struct FDebugCaptureStop
 * @brief Payload of Debug.StopCapture.
 */
struct FDebugCaptureStop final
{
    /* */
};

/**
 * @struct FDebugCaptureResult
 * @brief A finished capture.
 */
struct FDebugCaptureResult final
{
    FString Name;
    TOptional<FString> File; /**< Empty when it could not be written: the log tells why. */
    UInt64 SampleCount = 0ULL;
    Script::FValue Summary; /**< From each statistic with numbers to their Maths::FSampleStatistics. */
};

namespace Topics
{

    /**
     * @namespace Debug
     * @brief Debug topics.
     */
    namespace Debug
    {

        /** @brief The last sample, by section. Custom is as modules last set it. */
        inline constexpr Runtime::TBusRequestTopic<FDebugStatsQuery, FDebugStats> GetStats = {
            .Name = "Debug.GetStats",
        };

        /**
         * @brief One statistic by name ("Frame.FrameRate"), or one section ("Frame").
         * @return Null when it has no value now, UnknownName when no statistic has that name.
         */
        inline constexpr Runtime::TBusRequestTopic<FString, Script::TScriptResult<Script::FValue>> GetStat = {
            .Name = "Debug.GetStat",
        };

        /** @brief A flat object from the names that match to their value, Null when they have none now. */
        inline constexpr Runtime::TBusRequestTopic<FDebugStatsFilter, Script::FValue> FindStats = {
            .Name = "Debug.FindStats",
        };

        /** @brief Each new sample, every DebugConfig.SamplePeriod. */
        inline constexpr Runtime::TBusEventTopic<FDebugStats> Sampled = {
            .Name = "Debug.Sampled",
        };

        /** @brief Validates and applies what the debug view displays, then returns it. */
        inline constexpr Runtime::TBusRequestTopic<FDebugDisplay, Script::TScriptResult<FDebugDisplay>> DisplayInfo = {
            .Name = "Debug.DisplayInfo",
        };

        /** @brief Retained: what the debug view displays. */
        inline constexpr Runtime::TBusEventTopic<FDebugDisplay> DisplayChanged = {
            .Name      = "Debug.DisplayChanged",
            .Retention = Runtime::EBusTopicRetention::Latest,
        };

        /**
         * @brief Publishes a number of the calling module, read like any statistic ("Custom.<Module>.<Name>").
         * @details It leaves with its module: from C++, through RegisterWithProvider with Debug.UnregisterOwner.
         */
        inline constexpr Runtime::TBusRequestTopic<FDebugCustomStat, Runtime::TRuntimeResult<void>> SetStat = {
            .Name = "Debug.SetStat",
        };

        /** @brief Forgets every number of a module. */
        inline constexpr Runtime::TBusCommandTopic<FServiceOwnerRelease> UnregisterOwner = {
            .Name = "Debug.UnregisterOwner",
        };

        /**
         * @brief Records statistics into <directory of the executable>/Captures/<Name>.json, replacing that file.
         * @details One at a time. The engine stopping, or Debug.StopCapture, ends it early.
         * @return The file.
         */
        inline constexpr Runtime::TBusRequestTopic<FDebugCaptureRequest, Script::TScriptResult<FString>> StartCapture = {
            .Name = "Debug.StartCapture",
        };

        /** @brief Ends the running capture now; an error when there is none. */
        inline constexpr Runtime::TBusRequestTopic<FDebugCaptureStop, Script::TScriptResult<FDebugCaptureResult>> StopCapture = {
            .Name = "Debug.StopCapture",
        };

        /** @brief A capture ended, whatever ended it. */
        inline constexpr Runtime::TBusEventTopic<FDebugCaptureResult> CaptureFinished = {
            .Name = "Debug.CaptureFinished",
        };

    } // namespace Debug

} // namespace Topics

} // namespace Lumen

/**
 * @file RuntimeService.hpp
 * @brief Live runtime loop settings and frame statistics.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineBus.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

#include <Script/ScriptError.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @struct FRuntimeLoopSettings
     * @brief Values the runtime loop reads every frame.
     */
    struct FRuntimeLoopSettings final
    {
        UInt32 MaxFrameRate  = 0U;
        Float64 MaxFrameTime = 0.0;
    };

    /**
     * @struct FRuntimeStat
     * @brief Frame timings and the latest renderer frame status.
     */
    struct FRuntimeStat final
    {
        UInt64 FrameCount                = 0ULL;
        Float64 FrameMilliseconds        = 0.0;
        Float64 AverageFrameMilliseconds = 0.0;
        Bool bHasRenderer                = false;
        FRenderFrameStatus Renderer{};
    };

    /**
     * @struct FRuntimeServiceQuery
     * @brief Payload of runtime requests that need no argument.
     */
    struct FRuntimeServiceQuery final
    {
        /* */
    };

    using FRuntimeLoopSettingsResult = TExpected<FRuntimeLoopSettings, Script::FScriptError>;

} // namespace Runtime

namespace Topics
{

    namespace Runtime
    {

        /** @brief Reads the values the loop currently uses. */
        inline constexpr ::Lumen::Runtime::TBusRequestTopic<::Lumen::Runtime::FRuntimeServiceQuery,
                                                            ::Lumen::Runtime::FRuntimeLoopSettings>
            GetLoopSettings = {
                .Name = "Runtime.GetLoopSettings",
        };

        /** @brief Validates and applies both loop settings, then returns the applied values. */
        inline constexpr ::Lumen::Runtime::TBusRequestTopic<::Lumen::Runtime::FRuntimeLoopSettings,
                                                            ::Lumen::Runtime::FRuntimeLoopSettingsResult>
            SetLoopSettings = {
                .Name = "Runtime.SetLoopSettings",
        };

        /** @brief Returns structured frame timings and renderer status. */
        inline constexpr ::Lumen::Runtime::TBusRequestTopic<::Lumen::Runtime::FRuntimeServiceQuery,
                                                            ::Lumen::Runtime::FRuntimeStat>
            GetStatistics = {
                .Name = "Runtime.GetStatistics",
        };

    } // namespace Runtime

} // namespace Topics

} // namespace Lumen

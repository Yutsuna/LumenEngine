/**
 * @file RuntimeService.hpp
 * @brief Live runtime loop settings. Frame statistics are Services/DebugService.hpp.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineBus.hpp>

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

    } // namespace Runtime

} // namespace Topics

} // namespace Lumen

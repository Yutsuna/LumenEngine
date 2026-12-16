/**
 * @file EngineRuntimeLoop.hpp
 * @brief Private ordered frame loop, frame pacing and OS exit signals.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineConfig.hpp>
#include <Engine/EngineRuntime.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        /**
         * @struct FFrameLimiter
         * @brief Caps the frame rate by sleeping until the next frame deadline.
         */
        struct FFrameLimiter
        {
            explicit FFrameLimiter ( UInt32 InMaxFrameRate ) noexcept;

            void Wait () noexcept;

            Float64 FrameBudget;
            Float64 NextDeadline;
        };

        /**
         * @class FEngineRuntimeLoop
         * @brief Publishes the ordered frame phases on the bus until exit is requested.
         */
        class FEngineRuntimeLoop final : public FNonCopyable
        {
        public:

            FEngineRuntimeLoop ( FEngineBus &InBus,
                                 const FRuntimeConfig &InRuntimeConfig,
                                 UInt32 InMaxFrameRate,
                                 Bool &InOutExitRequested,
                                 Bool &InOutInterrupted ) noexcept;

        public:

            /** @brief Runs frames; InAtFrameBoundary is invoked at the head of each, before Frame.Input. */
            [[nodiscard]] FEngineRunSummary Run ( const TDelegateCallback<> &InAtFrameBoundary ) noexcept;

            static void BindExitSignals () noexcept;
            static void UnbindExitSignals () noexcept;
            static void ResetExitSignal () noexcept;

        private:

            FEngineBus &Bus;
            const FRuntimeConfig &RuntimeConfig;
            FFrameLimiter Limiter;
            Bool &bExitRequested;
            Bool &bInterrupted;
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen

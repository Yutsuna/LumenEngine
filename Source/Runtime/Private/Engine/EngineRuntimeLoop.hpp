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

            /**
             * @brief Changes the cap; 0 lifts it. A no-op when unchanged; otherwise the next frame
             *        starts a fresh deadline, so neither a stale one nor the old cap leaks into it.
             */
            void SetMaxFrameRate ( UInt32 InMaxFrameRate ) noexcept;

            void Wait () noexcept;

            UInt32 MaxFrameRate;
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

            /**
             * @param InRuntimeConfig Read every frame (MaxFrameTime), so live changes apply at once.
             * @param InMaxFrameRate Read every frame, same contract.
             * @param InOutCounters Added up every tick; ModuleCount stays the caller's.
             */
            FEngineRuntimeLoop ( FEngineBus &InBus,
                                 const FRuntimeConfig &InRuntimeConfig,
                                 const UInt32 &InMaxFrameRate,
                                 FRuntimeLoopCounters &InOutCounters,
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
            const UInt32 &MaxFrameRate;
            FFrameLimiter Limiter;
            FRuntimeLoopCounters &Counters;
            Bool &bExitRequested;
            Bool &bInterrupted;
        };

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen

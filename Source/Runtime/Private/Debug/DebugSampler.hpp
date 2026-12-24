/**
 * @file DebugSampler.hpp
 * @brief From two readings of the engine counters to debug statistics. Reads no clock and no counter itself.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineBus.hpp>
#include <Engine/EngineRuntime.hpp>

#include <HAL/PlatformResources.hpp>

#include <Renderer/Execution/RenderFrameTypes.hpp>

#include <Services/DebugService.hpp>
#include <Services/WorldService.hpp>

#include <Templates/Optional.hpp>

namespace Lumen
{

namespace Runtime
{

    namespace Internal
    {

        /**
         * @struct FDebugSample
         * @brief One reading of every counter. A source that did not answer is empty.
         */
        struct FDebugSample final
        {
            Float64 Seconds         = 0.0; /**< When it was read. */
            UInt32 LogicalCoreCount = 0U;
            FRuntimeLoopCounters Loop;
            FBusStatistics Bus;
            TOptional<HAL::FResourceUsage> Resources;
            TOptional<FWorldStatistics> Worlds;
            TOptional<FRenderFrameStatus> Render; /**< Empty without an open render session. */
            Float64 PresentSeconds      = 0.0;    /**< When Render->PresentCount was last seen to change. */
            Float64 WorstPresentSeconds = 0.0;    /**< Longest time between two images since the previous sample. */
            Bool bFrameCapped           = false;  /**< The screen or a maximum rate may hold images back. */
        };

        /**
         * @struct FDebugReader
         * @brief What a reader of the counters keeps between two samples. Each has its own, so that a capture does not
         *        shorten the averages of the service.
         */
        struct FDebugReader final
        {
            TOptional<FDebugSample> LastSample;
            Float64 WorstTickSeconds       = 0.0;  /**< Since LastSample. */
            UInt64 WorstPresentNanoseconds = 0ULL; /**< Since LastSample. */

            /** @brief Whether InPeriod seconds went by, or no sample was taken yet. */
            [[nodiscard]] Bool IsDue ( Float64 InSeconds, Float64 InPeriod ) const noexcept;

            /** @brief Keeps the longest of each; 0 for what did not happen. */
            void KeepWorst ( Float64 InTickSeconds, UInt64 InPresentNanoseconds ) noexcept;
        };

        /**
         * @brief Totals of InCurrent, and averages over the time that separates it from InPrevious.
         * @param InPrevious Empty for a first sample: averages stay empty.
         * @details A counter that went back to 0 between the two gives no average, never a negative one.
         */
        [[nodiscard]] FDebugStats MakeDebugStats ( const TOptional<FDebugSample> &InPrevious,
                                                   const FDebugSample &InCurrent ) noexcept;

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen

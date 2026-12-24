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
         * @brief Totals of InCurrent, and averages over the time that separates it from InPrevious.
         * @param InPrevious Empty for a first sample: averages stay empty.
         * @details A counter that went back to 0 between the two gives no average, never a negative one.
         */
        [[nodiscard]] FDebugStats MakeDebugStats ( const TOptional<FDebugSample> &InPrevious,
                                                   const FDebugSample &InCurrent ) noexcept;

    } // namespace Internal

} // namespace Runtime

} // namespace Lumen

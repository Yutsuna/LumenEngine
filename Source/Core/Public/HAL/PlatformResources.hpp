/**
 * @file PlatformResources.hpp
 * @brief CPU time and memory consumed by this process.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <CoreExport.hpp>

#include <Templates/Optional.hpp>

namespace Lumen
{

namespace HAL
{

    /**
     * @struct FResourceUsage
     * @brief What this process consumes, and the machine capacity its memory compares to.
     */
    struct CORE_EXPORT FResourceUsage final
    {
        /** CPU time of every thread since the process started, user and kernel. Only differences give a load. */
        Float64 ProcessCpuSeconds = 0.0;
        /** Physical memory this process occupies now. */
        UInt64 ProcessBytes = 0ULL;
        /** Physical memory of the machine, a fixed capacity: other processes are not measured. */
        UInt64 SystemTotalBytes = 0ULL;
    };

    /**
     * @struct FPlatformResources
     * @brief Process resource counters. Sample is common; each platform implements the three queries.
     */
    struct CORE_EXPORT FPlatformResources final
    {
        /**
         * @brief Reads every counter at once. Costs system calls: call it periodically, not per operation.
         * @return Empty when the system refuses one of the queries.
         */
        [[nodiscard]] static TOptional<FResourceUsage> Sample () noexcept;

    private:

        [[nodiscard]] static TOptional<Float64> QueryProcessCpuSeconds () noexcept;
        [[nodiscard]] static TOptional<UInt64> QueryProcessBytes () noexcept;
        [[nodiscard]] static TOptional<UInt64> QuerySystemTotalBytes () noexcept;
    };

} // namespace HAL

} // namespace Lumen

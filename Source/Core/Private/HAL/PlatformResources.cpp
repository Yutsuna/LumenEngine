/**
 * @file PlatformResources.cpp
 * @brief Platform-independent part of the process resource counters.
 */

#include <HAL/PlatformResources.hpp>

/**
 * Public
 */

Lumen::TOptional<Lumen::HAL::FResourceUsage> Lumen::HAL::FPlatformResources::Sample () noexcept
{
    LUMEN_OPTIONAL( CpuSeconds, QueryProcessCpuSeconds() );
    LUMEN_OPTIONAL( OccupiedBytes, QueryProcessBytes() );
    LUMEN_OPTIONAL( TotalBytes, QuerySystemTotalBytes() );
    return TOptional<FResourceUsage>(
        { .ProcessCpuSeconds = CpuSeconds, .ProcessBytes = OccupiedBytes, .SystemTotalBytes = TotalBytes } );
}

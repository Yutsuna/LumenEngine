/**
 * @file PlatformResourcesBenchmarks.cpp
 * @brief Cost of one FPlatformResources::Sample, which decides how often it may be called.
 */

#include <Benchmarks/Benchmark.hpp>
#include <Benchmarks/BenchmarkOptimizer.hpp>

#include <HAL/PlatformResources.hpp>

namespace Lumen
{

LUMEN_BENCHMARK( FPlatformResources, Sample )
{
    for ( auto _ : State )
    {
        const TOptional<HAL::FResourceUsage> Usage = HAL::FPlatformResources::Sample();
        Benchmarks::DoNotOptimize( Usage );
    }
}

} // namespace Lumen

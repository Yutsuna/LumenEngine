/**
 * @file PlatformResourcesTests.cpp
 * @brief Functional tests for FPlatformResources.
 */

#include <Benchmarks/BenchmarkOptimizer.hpp>

#include <HAL/PlatformResources.hpp>
#include <HAL/PlatformTime.hpp>

#include <Templates/Vector.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    LUMEN_TEST( FPlatformResources_Sample, ReportsAPlausibleProcess )
    {
        const TOptional<HAL::FResourceUsage> Usage = HAL::FPlatformResources::Sample();
        LUMEN_CHECK_HAS_VALUE( Usage );

        LUMEN_CHECK_TRUE( Usage->ProcessCpuSeconds >= 0.0 );
        LUMEN_CHECK_TRUE( Usage->ProcessBytes > 0ULL );
        LUMEN_CHECK_TRUE( Usage->ProcessBytes <= Usage->SystemTotalBytes );
    }

    LUMEN_TEST( FPlatformResources_Sample, SystemTotalIsAFixedCapacity )
    {
        const TOptional<HAL::FResourceUsage> First  = HAL::FPlatformResources::Sample();
        const TOptional<HAL::FResourceUsage> Second = HAL::FPlatformResources::Sample();
        LUMEN_CHECK_HAS_VALUE( First );
        LUMEN_CHECK_HAS_VALUE( Second );

        LUMEN_CHECK_EQ( First->SystemTotalBytes, Second->SystemTotalBytes );
    }

    LUMEN_TEST( FPlatformResources_Sample, CpuTimeAdvancesWhileWorking )
    {
        constexpr Float64 WantedCpuSeconds = 0.05;
        constexpr Float64 PatienceSeconds  = 20.0;

        const TOptional<HAL::FResourceUsage> Start = HAL::FPlatformResources::Sample();
        LUMEN_CHECK_HAS_VALUE( Start );

        /**
         * INFO: Works until the counter moved rather than for a fixed time: a loaded machine only makes it longer.
         */

        const Float64 Deadline = HAL::FPlatformTime::Seconds() + PatienceSeconds;
        Float64 LastCpuSeconds = Start->ProcessCpuSeconds;
        UInt64 Accumulator     = 1ULL;
        while ( LastCpuSeconds - Start->ProcessCpuSeconds < WantedCpuSeconds and HAL::FPlatformTime::Seconds() < Deadline )
        {
            for ( UInt64 Step = 0ULL; Step < 100'000ULL; ++Step )
            {
                Accumulator = Accumulator * 6364136223846793005ULL + Step;
                Benchmarks::DoNotOptimize( Accumulator );
            }
            const TOptional<HAL::FResourceUsage> Now = HAL::FPlatformResources::Sample();
            LUMEN_CHECK_HAS_VALUE( Now );
            LUMEN_CHECK_TRUE( Now->ProcessCpuSeconds >= LastCpuSeconds );
            LastCpuSeconds = Now->ProcessCpuSeconds;
        }

        LUMEN_CHECK_TRUE( LastCpuSeconds - Start->ProcessCpuSeconds >= WantedCpuSeconds );
    }

    LUMEN_TEST( FPlatformResources_Sample, CpuTimeStaysStillWhileSleeping )
    {
        constexpr Float64 SleepSeconds = 0.3;

        const TOptional<HAL::FResourceUsage> Start = HAL::FPlatformResources::Sample();
        HAL::FPlatformTime::Sleep( SleepSeconds );
        const TOptional<HAL::FResourceUsage> End = HAL::FPlatformResources::Sample();
        LUMEN_CHECK_HAS_VALUE( Start );
        LUMEN_CHECK_HAS_VALUE( End );

        LUMEN_CHECK_TRUE( End->ProcessCpuSeconds - Start->ProcessCpuSeconds < SleepSeconds * 0.5 );
    }

    LUMEN_TEST( FPlatformResources_Sample, ProcessBytesFollowTouchedMemory )
    {
        constexpr USize BlockBytes = 64ULL * 1024ULL * 1024ULL;

        const TOptional<HAL::FResourceUsage> Before = HAL::FPlatformResources::Sample();
        LUMEN_CHECK_HAS_VALUE( Before );

        /** Written, not only reserved: an untouched page occupies no physical memory. */
        TVector<UInt8> Block( BlockBytes, static_cast<UInt8>( 1U ) );
        Benchmarks::DoNotOptimize( Block );
        const TOptional<HAL::FResourceUsage> During = HAL::FPlatformResources::Sample();
        LUMEN_CHECK_HAS_VALUE( During );

        LUMEN_CHECK_TRUE( During->ProcessBytes >= Before->ProcessBytes + BlockBytes / 2ULL );
    }

} // namespace

} // namespace Lumen

/**
 * @file Statistics.hpp
 * @brief Distribution of a series of measures.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <CoreExport.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Maths
{

    /**
     * @struct FSampleStatistics
     * @brief Distribution of a series, in the unit of its samples.
     */
    struct CORE_EXPORT FSampleStatistics final
    {
        Float64 Min    = 0.0;
        Float64 Max    = 0.0;
        Float64 Mean   = 0.0;
        Float64 Median = 0.0;
        /** The smallest sample at least 95 % of the series does not exceed: always a measured value (nearest rank). */
        Float64 P95 = 0.0;
        /** Same as P95, for 99 % of the series. */
        Float64 P99 = 0.0;
        /** Sample standard deviation (n - 1); zero for fewer than two samples. */
        Float64 StdDev = 0.0;
        /** StdDev in percent of the mean; zero unless the mean is positive. */
        Float64 CoefficientOfVariation = 0.0;
    };

    /**
     * @brief Computes the distribution of InSamples; every field is zero for an empty series.
     * @param InSamples Finite values, in any order. Taken by value because it is sorted in place.
     */
    [[nodiscard]] CORE_EXPORT FSampleStatistics ComputeSampleStatistics ( TVector<Float64> InSamples ) noexcept;

} // namespace Maths

} // namespace Lumen

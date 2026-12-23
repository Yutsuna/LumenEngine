/**
 * @file Statistics.cpp
 * @brief Implementation of the sample statistics.
 */

#include <Maths/Statistics.hpp>

#include <Algo/ForEach.hpp>
#include <Algo/Sort.hpp>

#include <Maths/Scalar.hpp>

/**
 * Private
 */

namespace
{

/**
 * @brief The nearest-rank percentile of a sorted, non-empty series.
 * @details The rank is computed on integers: no rounding error can move it to the next sample.
 */
inline Lumen::Float64 FindPercentile ( const Lumen::TVector<Lumen::Float64> &InSorted, const Lumen::USize InPercent ) noexcept
{
    const Lumen::USize Rank = ( ( InSorted.size() * InPercent ) + 99ULL ) / 100ULL;
    return InSorted[Rank - 1ULL];
}

} // namespace

/**
 * Public
 */

Lumen::Maths::FSampleStatistics Lumen::Maths::ComputeSampleStatistics ( TVector<Float64> InSamples ) noexcept
{
    FSampleStatistics Statistics;
    if ( InSamples.empty() )
    {
        return Statistics;
    }

    Algo::Sort( InSamples );

    const USize Count  = InSamples.size();
    const USize Middle = Count / 2ULL;
    Statistics.Min     = InSamples.front();
    Statistics.Max     = InSamples.back();
    Statistics.Median  = Count % 2ULL == 1ULL ? InSamples[Middle] : ( InSamples[Middle - 1ULL] + InSamples[Middle] ) * 0.5;
    Statistics.P95     = FindPercentile( InSamples, 95ULL );
    Statistics.P99     = FindPercentile( InSamples, 99ULL );

    Float64 Sum = 0.0;
    Algo::ForEach( InSamples, [&Sum] ( const Float64 InSample ) noexcept
    {
        Sum += InSample;
    } );
    Statistics.Mean = Sum / static_cast<Float64>( Count );

    if ( Count > 1ULL )
    {
        Float64 SquaredDeviations = 0.0;
        Algo::ForEach( InSamples, [&SquaredDeviations, Mean = Statistics.Mean] ( const Float64 InSample ) noexcept
        {
            const Float64 Difference = InSample - Mean;
            SquaredDeviations += Difference * Difference;
        } );
        Statistics.StdDev = Sqrt( SquaredDeviations / static_cast<Float64>( Count - 1ULL ) );
    }

    Statistics.CoefficientOfVariation = Statistics.Mean > 0.0 ? Statistics.StdDev / Statistics.Mean * 100.0 : 0.0;
    return Statistics;
}

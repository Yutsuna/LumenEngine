/**
 * @file StatisticsTests.cpp
 * @brief Functional tests for Maths::ComputeSampleStatistics.
 */

#include <Maths/Scalar.hpp>
#include <Maths/Statistics.hpp>

#include <Tests/UnitTest.hpp>

#include <utility>

namespace Lumen
{

namespace
{

    /** @brief The integers InCount down to 1: unsorted on purpose. */
    [[nodiscard]] TVector<Float64> MakeDescendingSeries ( const USize InCount ) noexcept
    {
        TVector<Float64> Samples;
        Samples.reserve( InCount );
        for ( USize Value = InCount; Value > 0ULL; --Value )
        {
            Samples.push_back( static_cast<Float64>( Value ) );
        }
        return Samples;
    }

    LUMEN_TEST( FSampleStatistics_Compute, EmptySeriesIsAllZero )
    {
        const Maths::FSampleStatistics Statistics = Maths::ComputeSampleStatistics( {} );

        LUMEN_CHECK_EQ( Statistics.Min, 0.0 );
        LUMEN_CHECK_EQ( Statistics.Max, 0.0 );
        LUMEN_CHECK_EQ( Statistics.Mean, 0.0 );
        LUMEN_CHECK_EQ( Statistics.Median, 0.0 );
        LUMEN_CHECK_EQ( Statistics.P95, 0.0 );
        LUMEN_CHECK_EQ( Statistics.P99, 0.0 );
        LUMEN_CHECK_EQ( Statistics.StdDev, 0.0 );
        LUMEN_CHECK_EQ( Statistics.CoefficientOfVariation, 0.0 );
    }

    LUMEN_TEST( FSampleStatistics_Compute, SingleSampleIsEveryPosition )
    {
        const Maths::FSampleStatistics Statistics = Maths::ComputeSampleStatistics( { 6.95 } );

        LUMEN_CHECK_EQ( Statistics.Min, 6.95 );
        LUMEN_CHECK_EQ( Statistics.Max, 6.95 );
        LUMEN_CHECK_EQ( Statistics.Mean, 6.95 );
        LUMEN_CHECK_EQ( Statistics.Median, 6.95 );
        LUMEN_CHECK_EQ( Statistics.P95, 6.95 );
        LUMEN_CHECK_EQ( Statistics.P99, 6.95 );
        LUMEN_CHECK_EQ( Statistics.StdDev, 0.0 );
        LUMEN_CHECK_EQ( Statistics.CoefficientOfVariation, 0.0 );
    }

    LUMEN_TEST( FSampleStatistics_Compute, OddCountMedianIsTheMiddleSample )
    {
        const Maths::FSampleStatistics Statistics = Maths::ComputeSampleStatistics( { 9.0, 1.0, 4.0 } );

        LUMEN_CHECK_EQ( Statistics.Min, 1.0 );
        LUMEN_CHECK_EQ( Statistics.Median, 4.0 );
        LUMEN_CHECK_EQ( Statistics.Max, 9.0 );
    }

    LUMEN_TEST( FSampleStatistics_Compute, EvenCountMedianIsTheMeanOfTheMiddlePair )
    {
        const Maths::FSampleStatistics Statistics = Maths::ComputeSampleStatistics( { 8.0, 1.0, 2.0, 4.0 } );

        LUMEN_CHECK_EQ( Statistics.Median, 3.0 );
        LUMEN_CHECK_EQ( Statistics.Mean, 3.75 );
    }

    LUMEN_TEST( FSampleStatistics_Compute, PercentilesAreMeasuredSamples )
    {
        const Maths::FSampleStatistics Hundred = Maths::ComputeSampleStatistics( MakeDescendingSeries( 100ULL ) );
        LUMEN_CHECK_EQ( Hundred.Median, 50.5 );
        LUMEN_CHECK_EQ( Hundred.P95, 95.0 );
        LUMEN_CHECK_EQ( Hundred.P99, 99.0 );

        /** 95 % of 20 samples is exactly 19 of them: a rounded-up rank would report the maximum instead. */
        const Maths::FSampleStatistics Twenty = Maths::ComputeSampleStatistics( MakeDescendingSeries( 20ULL ) );
        LUMEN_CHECK_EQ( Twenty.P95, 19.0 );
        LUMEN_CHECK_EQ( Twenty.P99, 20.0 );

        const Maths::FSampleStatistics Pair = Maths::ComputeSampleStatistics( MakeDescendingSeries( 2ULL ) );
        LUMEN_CHECK_EQ( Pair.P95, 2.0 );
        LUMEN_CHECK_EQ( Pair.P99, 2.0 );
    }

    LUMEN_TEST( FSampleStatistics_Compute, OneHitchMovesTheMaximumButNotP95 )
    {
        TVector<Float64> Frames( 99ULL, 7.0 );
        Frames.push_back( 500.0 );
        const Maths::FSampleStatistics Statistics = Maths::ComputeSampleStatistics( std::move( Frames ) );

        LUMEN_CHECK_EQ( Statistics.Max, 500.0 );
        LUMEN_CHECK_EQ( Statistics.P95, 7.0 );
        LUMEN_CHECK_EQ( Statistics.P99, 7.0 );
        LUMEN_CHECK_TRUE( Statistics.Mean > 7.0 );
    }

    LUMEN_TEST( FSampleStatistics_Compute, SpreadUsesTheSampleDeviation )
    {
        /** Mean 5, squared deviations 9 + 1 + 1 + 1 + 0 + 0 + 4 + 16 = 32, over n - 1 = 7. */
        const Maths::FSampleStatistics Statistics = Maths::ComputeSampleStatistics( { 2.0, 4.0, 4.0, 4.0, 5.0, 5.0, 7.0, 9.0 } );

        LUMEN_CHECK_EQ( Statistics.Mean, 5.0 );
        LUMEN_CHECK_TRUE( Maths::Abs( Statistics.StdDev - Maths::Sqrt( 32.0 / 7.0 ) ) < 1.0E-12 );
        LUMEN_CHECK_TRUE( Maths::Abs( Statistics.CoefficientOfVariation - Statistics.StdDev * 20.0 ) < 1.0E-12 );
    }

    LUMEN_TEST( FSampleStatistics_Compute, CoefficientOfVariationNeedsAPositiveMean )
    {
        LUMEN_CHECK_EQ( Maths::ComputeSampleStatistics( { -3.0, 3.0 } ).CoefficientOfVariation, 0.0 );
        LUMEN_CHECK_EQ( Maths::ComputeSampleStatistics( { -4.0, -2.0 } ).CoefficientOfVariation, 0.0 );
    }

} // namespace

} // namespace Lumen

/**
 * @file PathTracingBvhEmissiveExtractor.cpp
 * @brief Implements the emissive listing: emitted power per triangle, then the normalized CDF sweep.
 */

#include <Renderer/PathTracing/Bvh/PathTracingBvhEmissiveExtractor.hpp>

#include <Maths/Scalar.hpp>
#include <Renderer/Lighting/SurfaceParams.hpp>

/**
 * Private
 */

namespace
{

/** @brief Builds the CDF of emissive surfaces for sampling. */
inline void BuildEmissiveCdf ( Lumen::TVector<Lumen::PathTracing::FPTPackedEmissive> &Emissives,
                               const Lumen::Float64 TotalPower ) noexcept
{
    Lumen::Float64 Running = 0.0;
    for ( Lumen::PathTracing::FPTPackedEmissive &Emissive : Emissives )
    {
        const Lumen::Float64 Probability = static_cast<Lumen::Float64>( Emissive.Probability ) / TotalPower;
        Running += Probability;
        Emissive.Probability = static_cast<Lumen::Float32>( Probability );
        Emissive.Cdf         = static_cast<Lumen::Float32>( Running );
    }

    Emissives.back().Cdf = 1.0F;
}

} // namespace

/**
 * Public
 */

Lumen::Float32 Lumen::PathTracing::FPTBvhEmissiveExtractor::Extract () noexcept
{
    Lumen::Float64 TotalPower = 0.0;
    for ( Lumen::USize Index = 0ULL; Index < Work.size(); ++Index )
    {

        /**
         * INFO: Emissive surface luminance.
         */

        const Lumen::Float32 Luminance =
            Lumen::Lighting::ComputeLuminance( Lumen::Lighting::ComputeEmittedRadiance( Surfaces[Work[Index].SurfaceIndex] ) );
        if ( not( Luminance > 0.0F ) )
        {
            continue;
        }

        /**
         * INFO: Emissive surface area.
         */

        const Lumen::Float32 Area  = Work[Index].Geometry.Area();
        const Lumen::Float32 Power = Area * Luminance;
        if ( not( Power > 0.0F ) or not Lumen::Maths::IsFinite( Power ) )
        {
            continue;
        }

        /**
         * INFO: Emissive surface power.
         */

        TotalPower += static_cast<Lumen::Float64>( Power );
        Emissives.push_back( FPTPackedEmissive{
            .TriangleIndex = SourceToOutput[Index],
            .Area          = Area,
            .Cdf           = 0.0F,
            .Probability   = Power,
        } );
    }

    if ( Emissives.empty() )
    {
        return 0.0F;
    }

    /**
     * INFO: Emissive surface CDF.
     */

    BuildEmissiveCdf( Emissives, TotalPower );
    return static_cast<Lumen::Float32>( TotalPower );
}

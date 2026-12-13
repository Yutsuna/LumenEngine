/**
 * @file PathTracingBvhEmissiveExtractor.cpp
 * @brief Implements the emissive listing: emitted power per triangle, then the normalized CDF sweep.
 */

#include <Renderer/PathTracing/Bvh/PathTracingBvhEmissiveExtractor.hpp>

#include <Maths/Scalar.hpp>

/**
 * Private
 */

namespace
{

/**
 * INFO: Luminance Weights, the ones the shader rank emitted radiance with.
 */
constexpr Lumen::Float32 LuminanceRed   = 0.2126F;
constexpr Lumen::Float32 LuminanceGreen = 0.7152F;
constexpr Lumen::Float32 LuminanceBlue  = 0.0722F;

/* */

/** @brief Luminance of the radiance a packed surface emits. */
inline Lumen::Float32 EmittedLuminance ( const Lumen::PathTracing::FPTPackedSurface &InSurface ) noexcept
{
    const Lumen::Maths::FVec3f &Emission = InSurface.Emission;

    return InSurface.EmissionStrength *
           ( ( LuminanceRed * Emission.X ) + ( LuminanceGreen * Emission.Y ) + ( LuminanceBlue * Emission.Z ) );
}

/* */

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

        const Lumen::Float32 Luminance = EmittedLuminance( Surfaces[Work[Index].SurfaceIndex] );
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

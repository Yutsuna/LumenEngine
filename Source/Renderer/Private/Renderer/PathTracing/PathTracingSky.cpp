/**
 * @file PathTracingSky.cpp
 * @brief Implements analytic sky, sun and cloud parameter packing.
 */

#include <Renderer/PathTracing/PathTracingSky.hpp>

#include <Maths/Scalar.hpp>

namespace
{

inline Lumen::Float32
SmoothStep ( const Lumen::Float32 InEdge0, const Lumen::Float32 InEdge1, const Lumen::Float32 InValue ) noexcept
{
    const Lumen::Float32 T = Lumen::Maths::Clamp( ( InValue - InEdge0 ) / ( InEdge1 - InEdge0 ), 0.0F, 1.0F );
    return T * T * ( 3.0F - ( 2.0F * T ) );
}

/* */

inline Lumen::Maths::FVec3f
LerpVec ( const Lumen::Maths::FVec3f &InA, const Lumen::Maths::FVec3f &InB, const Lumen::Float32 InT ) noexcept
{
    return InA + ( InB - InA ) * InT;
}

} // namespace

/**
 * Public
 */

Lumen::PathTracing::FPTEnvironmentParams
Lumen::PathTracing::BuildEnvironmentParams ( const FRenderEnvironment &InEnvironment,
                                             const TOptional<Maths::FVec3f> &InUniformSkyOverride ) noexcept
{
    const Maths::FVec3f SunDirection = InEnvironment.SunDirection.NormalizeOr( Maths::FVec3f{ 0.0F, 1.0F, 0.0F } );

    /**
     * INFO: Compute 1 - CosAngularRadius in double precision because solar angular radii sit near 1.0
     *       where Float32 loses most of its mantissa digits.
     */
    const Float64 OneMinusCos = 1.0 - static_cast<Float64>( InEnvironment.SunCosAngularRadius );
    const Float32 SolidAngle  = static_cast<Float32>( 2.0 * Maths::Pi<Float64> * ( OneMinusCos > 0.0 ? OneMinusCos : 0.0 ) );

    const FPTSunParams Sun{
        .Direction        = SunDirection,
        .CosAngularRadius = InEnvironment.SunCosAngularRadius,
        .Irradiance       = InEnvironment.SunColor,
        .SolidAngle       = SolidAngle,
    };

    if ( InUniformSkyOverride )
    {
        return FPTEnvironmentParams{
            .Sun = Sun,
            .Sky =
                FPTSkyParams{
                    .ZenithRadiance  = *InUniformSkyOverride,
                    .PaddingZenith   = 0.0F,
                    .HorizonRadiance = *InUniformSkyOverride,
                    .PaddingHorizon  = 0.0F,
                    .GroundRadiance  = *InUniformSkyOverride,
                    .PaddingGround   = 0.0F,
                },
            .Clouds = FPTCloudParams{},
        };
    }

    const Float32 Elevation    = SunDirection.Y;
    const Float32 DayFactor    = SmoothStep( -0.08F, 0.25F, Elevation );
    const Float32 TwilightTerm = ( Elevation - 0.02F ) / 0.12F;
    const Float32 Twilight     = Maths::Exp( -( TwilightTerm * TwilightTerm ) );
    const Float32 Haze         = Maths::Clamp( ( InEnvironment.Turbidity - 1.0F ) * 0.1F, 0.0F, 0.6F );

    constexpr Maths::FVec3f NightZenith     = { 0.004F, 0.006F, 0.015F };
    constexpr Maths::FVec3f NightHorizon    = { 0.008F, 0.012F, 0.024F };
    constexpr Maths::FVec3f ClearDayZenith  = { 0.14F, 0.34F, 0.85F };
    constexpr Maths::FVec3f ClearDayHorizon = { 0.48F, 0.66F, 0.90F };
    constexpr Maths::FVec3f HazeTint        = { 0.62F, 0.64F, 0.66F };
    constexpr Maths::FVec3f TwilightZenith  = { 0.10F, 0.14F, 0.32F };
    constexpr Maths::FVec3f TwilightHorizon = { 0.72F, 0.32F, 0.12F };

    const Maths::FVec3f DayZenith  = LerpVec( ClearDayZenith, HazeTint, Haze * 0.5F );
    const Maths::FVec3f DayHorizon = LerpVec( ClearDayHorizon, HazeTint, Haze );

    const Maths::FVec3f Zenith  = LerpVec( LerpVec( NightZenith, DayZenith, DayFactor ), TwilightZenith, Twilight * 0.45F );
    const Maths::FVec3f Horizon = LerpVec( LerpVec( NightHorizon, DayHorizon, DayFactor ), TwilightHorizon, Twilight * 0.65F );
    const Maths::FVec3f Ground  = Horizon * 0.22F;

    return FPTEnvironmentParams{
        .Sun = Sun,
        .Sky =
            FPTSkyParams{
                .ZenithRadiance  = Zenith,
                .PaddingZenith   = 0.0F,
                .HorizonRadiance = Horizon,
                .PaddingHorizon  = 0.0F,
                .GroundRadiance  = Ground,
                .PaddingGround   = 0.0F,
            },
        .Clouds =
            FPTCloudParams{
                .Altitude   = InEnvironment.CloudAltitude,
                .Thickness  = InEnvironment.CloudThickness,
                .Density    = InEnvironment.CloudDensity,
                .Coverage   = InEnvironment.CloudCoverage,
                .WindOffset = InEnvironment.CloudWindOffset,
                .SeedOffset = static_cast<Float32>( InEnvironment.CloudSeed ),
                .PaddingA   = 0.0F,
                .PaddingB   = 0.0F,
            },
    };
}

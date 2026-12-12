/**
 * @file PathTracingSky.cpp
 * @brief Implements analytic sky, sun and cloud parameter packing.
 */

#include <Renderer/PathTracing/PathTracingSky.hpp>

#include <Maths/Scalar.hpp>

/**
 * Private
 */

namespace
{

struct FPTSkyPalette final
{
    static constexpr Lumen::Maths::FVec3f NightZenith     = { 0.004F, 0.006F, 0.015F };
    static constexpr Lumen::Maths::FVec3f NightHorizon    = { 0.008F, 0.012F, 0.024F };
    static constexpr Lumen::Maths::FVec3f ClearDayZenith  = { 0.14F, 0.34F, 0.85F };
    static constexpr Lumen::Maths::FVec3f ClearDayHorizon = { 0.48F, 0.66F, 0.90F };
    static constexpr Lumen::Maths::FVec3f HazeTint        = { 0.62F, 0.64F, 0.66F };
    static constexpr Lumen::Maths::FVec3f TwilightZenith  = { 0.10F, 0.14F, 0.32F };
    static constexpr Lumen::Maths::FVec3f TwilightHorizon = { 0.72F, 0.32F, 0.12F };

    static constexpr Lumen::Float32 DayTransitionStart   = -0.08F;
    static constexpr Lumen::Float32 DayTransitionEnd     = 0.25F;
    static constexpr Lumen::Float32 TwilightCenter       = 0.02F;
    static constexpr Lumen::Float32 TwilightWidth        = 0.12F;
    static constexpr Lumen::Float32 TwilightZenithBlend  = 0.45F;
    static constexpr Lumen::Float32 TwilightHorizonBlend = 0.65F;
    static constexpr Lumen::Float32 HazeScale            = 0.1F;
    static constexpr Lumen::Float32 MaxHaze              = 0.6F;
    static constexpr Lumen::Float32 ZenithHazeWeight     = 0.5F;
    static constexpr Lumen::Float32 GroundAlbedoScale    = 0.22F;
};

/* */

[[nodiscard]] inline Lumen::Float32
SmoothStep ( const Lumen::Float32 InEdge0, const Lumen::Float32 InEdge1, const Lumen::Float32 InValue ) noexcept
{
    if ( InEdge1 <= InEdge0 ) [[unlikely]]
    {
        return InValue < InEdge0 ? 0.0F : 1.0F;
    }
    const Lumen::Float32 T = Lumen::Maths::Clamp( ( InValue - InEdge0 ) / ( InEdge1 - InEdge0 ), 0.0F, 1.0F );
    return T * T * ( 3.0F - ( 2.0F * T ) );
}

/* */

[[nodiscard]] inline Lumen::Maths::FVec3f
LerpVec ( const Lumen::Maths::FVec3f &InA, const Lumen::Maths::FVec3f &InB, const Lumen::Float32 InT ) noexcept
{
    return InA + ( InB - InA ) * InT;
}

/* */

[[nodiscard]] Lumen::PathTracing::FPTSunParams BuildSunParams ( const Lumen::FRenderEnvironment &InEnvironment,
                                                                const Lumen::Maths::FVec3f &InSunDirection ) noexcept
{
    const Lumen::Float64 OneMinusCos = 1.0 - static_cast<Lumen::Float64>( InEnvironment.SunCosAngularRadius );
    const Lumen::Float32 SolidAngle =
        static_cast<Lumen::Float32>( 2.0 * Lumen::Maths::Pi<Lumen::Float64> * ( OneMinusCos > 0.0 ? OneMinusCos : 0.0 ) );

    return Lumen::PathTracing::FPTSunParams{
        .Direction        = InSunDirection,
        .CosAngularRadius = InEnvironment.SunCosAngularRadius,
        .Irradiance       = InEnvironment.SunColor,
        .SolidAngle       = SolidAngle,
    };
}

/* */

[[nodiscard]] Lumen::PathTracing::FPTSkyParams BuildAnalyticSkyParams ( const Lumen::FRenderEnvironment &InEnvironment,
                                                                        const Lumen::Maths::FVec3f &InSunDirection ) noexcept
{
    const Lumen::Float32 Elevation = InSunDirection.Y;
    const Lumen::Float32 DayFactor = SmoothStep( FPTSkyPalette::DayTransitionStart, FPTSkyPalette::DayTransitionEnd, Elevation );
    const Lumen::Float32 TwilightTerm = ( Elevation - FPTSkyPalette::TwilightCenter ) / FPTSkyPalette::TwilightWidth;
    const Lumen::Float32 Twilight     = Lumen::Maths::Exp( -( TwilightTerm * TwilightTerm ) );
    const Lumen::Float32 Haze =
        Lumen::Maths::Clamp( ( InEnvironment.Turbidity - 1.0F ) * FPTSkyPalette::HazeScale, 0.0F, FPTSkyPalette::MaxHaze );

    const Lumen::Maths::FVec3f DayZenith =
        LerpVec( FPTSkyPalette::ClearDayZenith, FPTSkyPalette::HazeTint, Haze * FPTSkyPalette::ZenithHazeWeight );
    const Lumen::Maths::FVec3f DayHorizon = LerpVec( FPTSkyPalette::ClearDayHorizon, FPTSkyPalette::HazeTint, Haze );

    const Lumen::Maths::FVec3f Zenith = LerpVec( LerpVec( FPTSkyPalette::NightZenith, DayZenith, DayFactor ),
                                                 FPTSkyPalette::TwilightZenith, Twilight * FPTSkyPalette::TwilightZenithBlend );
    const Lumen::Maths::FVec3f Horizon =
        LerpVec( LerpVec( FPTSkyPalette::NightHorizon, DayHorizon, DayFactor ), FPTSkyPalette::TwilightHorizon,
                 Twilight * FPTSkyPalette::TwilightHorizonBlend );
    const Lumen::Maths::FVec3f Ground = Horizon * FPTSkyPalette::GroundAlbedoScale;

    return Lumen::PathTracing::FPTSkyParams{
        .ZenithRadiance  = Zenith,
        .PaddingZenith   = 0.0F,
        .HorizonRadiance = Horizon,
        .PaddingHorizon  = 0.0F,
        .GroundRadiance  = Ground,
        .PaddingGround   = 0.0F,
    };
}

/* */

[[nodiscard]] Lumen::PathTracing::FPTCloudParams BuildCloudParams ( const Lumen::FRenderEnvironment &InEnvironment ) noexcept
{
    return Lumen::PathTracing::FPTCloudParams{
        .Altitude   = InEnvironment.CloudAltitude,
        .Thickness  = InEnvironment.CloudThickness,
        .Density    = InEnvironment.CloudDensity,
        .Coverage   = InEnvironment.CloudCoverage,
        .WindOffset = InEnvironment.CloudWindOffset,
        .SeedOffset = static_cast<Lumen::Float32>( InEnvironment.CloudSeed ),
        .PaddingA   = 0.0F,
        .PaddingB   = 0.0F,
    };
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
    const FPTSunParams Sun           = BuildSunParams( InEnvironment, SunDirection );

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

    return FPTEnvironmentParams{
        .Sun    = Sun,
        .Sky    = BuildAnalyticSkyParams( InEnvironment, SunDirection ),
        .Clouds = BuildCloudParams( InEnvironment ),
    };
}

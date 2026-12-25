/**
 * @file EnvironmentParams.cpp
 * @brief Implements analytic sky, sun and cloud parameter packing.
 */

#include <Renderer/Lighting/EnvironmentParams.hpp>

#include <Maths/Scalar.hpp>

/**
 * Private
 */

namespace
{

struct FSkyPalette final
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

    /**
     * Brings the palette, authored as display colours, to radiance relative to the sun irradiance: a clear
     * noon sky then lights a horizontal surface about four times less than the sun does, as outdoors, and a
     * sunlit white surface is several times brighter than the blue sky behind it.
     */
    static constexpr Lumen::Float32 RadianceScale = 0.2F;
};

/** Exposure target: the scene light level (sun on the ground plus sky) mapped to the middle of the tone curve. */
constexpr Lumen::Float32 AutoExposureKey = 1.6F;
/** Exposure range of the automatic exposure: night stays dark instead of being lifted to day brightness. */
constexpr Lumen::Float32 AutoExposureMin = 0.25F;
constexpr Lumen::Float32 AutoExposureMax = 12.0F;
/** Hemispherical integral of a uniform radiance against the cosine: irradiance = Pi * radiance. */
constexpr Lumen::Float32 SkyIrradiancePerRadiance = Lumen::Maths::Pi<Lumen::Float32>;
/** Weight of the zenith colour against the horizon colour in the average sky radiance. */
constexpr Lumen::Float32 SkyZenithAverageWeight = 0.5F;

/* */

inline Lumen::Float32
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

inline Lumen::Maths::FVec3f
LerpVec ( const Lumen::Maths::FVec3f &InA, const Lumen::Maths::FVec3f &InB, const Lumen::Float32 InT ) noexcept
{
    return InA + ( InB - InA ) * InT;
}

/* */

Lumen::Lighting::FSunParams BuildSunParams ( const Lumen::FRenderEnvironment &InEnvironment,
                                             const Lumen::Maths::FVec3f &InSunDirection ) noexcept
{
    const Lumen::Float64 OneMinusCos = 1.0 - static_cast<Lumen::Float64>( InEnvironment.SunCosAngularRadius );
    const Lumen::Float32 SolidAngle =
        static_cast<Lumen::Float32>( 2.0 * Lumen::Maths::Pi<Lumen::Float64> * ( OneMinusCos > 0.0 ? OneMinusCos : 0.0 ) );

    return Lumen::Lighting::FSunParams{
        .Direction        = InSunDirection,
        .CosAngularRadius = InEnvironment.SunCosAngularRadius,
        .Irradiance       = InEnvironment.SunColor,
        .SolidAngle       = SolidAngle,
    };
}

/* */

Lumen::Lighting::FSkyParams BuildAnalyticSkyParams ( const Lumen::FRenderEnvironment &InEnvironment,
                                                     const Lumen::Maths::FVec3f &InSunDirection ) noexcept
{
    const Lumen::Float32 Elevation    = InSunDirection.Y;
    const Lumen::Float32 DayFactor    = SmoothStep( FSkyPalette::DayTransitionStart, FSkyPalette::DayTransitionEnd, Elevation );
    const Lumen::Float32 TwilightTerm = ( Elevation - FSkyPalette::TwilightCenter ) / FSkyPalette::TwilightWidth;
    const Lumen::Float32 Twilight     = Lumen::Maths::Exp( -( TwilightTerm * TwilightTerm ) );
    const Lumen::Float32 Haze =
        Lumen::Maths::Clamp( ( InEnvironment.Turbidity - 1.0F ) * FSkyPalette::HazeScale, 0.0F, FSkyPalette::MaxHaze );

    const Lumen::Maths::FVec3f DayZenith =
        LerpVec( FSkyPalette::ClearDayZenith, FSkyPalette::HazeTint, Haze * FSkyPalette::ZenithHazeWeight );
    const Lumen::Maths::FVec3f DayHorizon = LerpVec( FSkyPalette::ClearDayHorizon, FSkyPalette::HazeTint, Haze );

    const Lumen::Maths::FVec3f Zenith  = LerpVec( LerpVec( FSkyPalette::NightZenith, DayZenith, DayFactor ),
                                                  FSkyPalette::TwilightZenith, Twilight * FSkyPalette::TwilightZenithBlend );
    const Lumen::Maths::FVec3f Horizon = LerpVec( LerpVec( FSkyPalette::NightHorizon, DayHorizon, DayFactor ),
                                                  FSkyPalette::TwilightHorizon, Twilight * FSkyPalette::TwilightHorizonBlend );
    return {
        .ZenithRadiance  = Zenith * FSkyPalette::RadianceScale,
        .PaddingZenith   = 0.0F,
        .HorizonRadiance = Horizon * FSkyPalette::RadianceScale,
        .GroundScale     = FSkyPalette::GroundAlbedoScale,
    };
}

/* */

Lumen::Lighting::FCloudParams BuildCloudParams ( const Lumen::FRenderEnvironment &InEnvironment ) noexcept
{
    return {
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

Lumen::Lighting::FEnvironmentParams
Lumen::Lighting::BuildEnvironmentParams ( const FRenderEnvironment &InEnvironment,
                                          const TOptional<Maths::FVec3f> &InUniformSkyOverride ) noexcept
{
    const Maths::FVec3f SunDirection = InEnvironment.SunDirection.NormalizeOr( Maths::FVec3f{ 0.0F, 1.0F, 0.0F } );
    const FSunParams Sun             = BuildSunParams( InEnvironment, SunDirection );

    if ( InUniformSkyOverride )
    {
        return FEnvironmentParams{
            .Sun = Sun,
            .Sky =
                FSkyParams{
                    .ZenithRadiance  = *InUniformSkyOverride,
                    .PaddingZenith   = 0.0F,
                    .HorizonRadiance = *InUniformSkyOverride,
                    .GroundScale     = 1.0F,
                },
            .Clouds = FCloudParams{},
        };
    }

    return {
        .Sun    = Sun,
        .Sky    = BuildAnalyticSkyParams( InEnvironment, SunDirection ),
        .Clouds = BuildCloudParams( InEnvironment ),
    };
}

/* */

Lumen::Float32 Lumen::Lighting::EstimateEnvironmentExposure ( const FEnvironmentParams &InEnvironment ) noexcept
{
    const Maths::FVec3f &Irradiance = InEnvironment.Sun.Irradiance;
    const Float32 SunLuminance      = ( Irradiance.X + Irradiance.Y + Irradiance.Z ) / 3.0F;
    const Float32 SunOnGround       = SunLuminance * Maths::Max( InEnvironment.Sun.Direction.Y, 0.0F );

    const Maths::FVec3f SkyAverage = InEnvironment.Sky.ZenithRadiance * SkyZenithAverageWeight +
                                     InEnvironment.Sky.HorizonRadiance * ( 1.0F - SkyZenithAverageWeight );
    const Float32 SkyOnGround      = SkyIrradiancePerRadiance * ( SkyAverage.X + SkyAverage.Y + SkyAverage.Z ) / 3.0F;

    const Float32 LightLevel = SunOnGround + SkyOnGround;
    if ( not Maths::IsFinite( LightLevel ) or LightLevel <= 0.0F ) [[unlikely]]
    {
        return AutoExposureMax;
    }
    return Maths::Clamp( AutoExposureKey / LightLevel, AutoExposureMin, AutoExposureMax );
}

/* */

Lumen::Lighting::FResolveParams Lumen::Lighting::BuildResolveParams ( const FImageSettings &InImage,
                                                                      const FEnvironmentParams &InEnvironment,
                                                                      const RHI::FRHIExtent3D &InInternalExtent,
                                                                      const RHI::FRHIExtent3D &InOutputExtent ) noexcept
{
    return FResolveParams{
        .InternalExtentX = static_cast<Float32>( InInternalExtent.Width ),
        .InternalExtentY = static_cast<Float32>( InInternalExtent.Height ),
        .RenderScale     = static_cast<Float32>( InInternalExtent.Width ) / static_cast<Float32>( InOutputExtent.Width ),
        .Exposure        = InImage.Exposure * ( InImage.bAutoExposure ? EstimateEnvironmentExposure( InEnvironment ) : 1.0F ),
    };
}

/**
 * @file SurfaceParams.cpp
 * @brief Implements surface packing.
 */

#include <Renderer/Lighting/SurfaceParams.hpp>

/**
 * Private
 */

namespace
{

/**
 * INFO: Rec. 709 weights, the ones the shaders use.
 */
constexpr Lumen::Maths::FVec3f LuminanceWeights{ 0.2126F, 0.7152F, 0.0722F };

} // namespace

/**
 * Public
 */

Lumen::Lighting::FPackedSurface Lumen::Lighting::PackSurface ( const FSurfaceDesc &InSurface ) noexcept
{
    return FPackedSurface{
        .BaseColor        = InSurface.BaseColor,
        .Metallic         = InSurface.Metallic,
        .Emission         = InSurface.Emission,
        .EmissionStrength = InSurface.EmissionStrength,
        .Roughness        = InSurface.Roughness,
        .Transmission     = InSurface.Metallic > 0.0F ? 0.0F : InSurface.Transmission,
        .Ior              = InSurface.IOR,
        .Clearcoat        = InSurface.Clearcoat,
    };
}

/* */

Lumen::Maths::FVec3f Lumen::Lighting::ComputeEmittedRadiance ( const FPackedSurface &InSurface ) noexcept
{
    return InSurface.Emission * InSurface.EmissionStrength;
}

/* */

Lumen::Float32 Lumen::Lighting::ComputeLuminance ( const Maths::FVec3f &InColor ) noexcept
{
    return LuminanceWeights.Dot( InColor );
}

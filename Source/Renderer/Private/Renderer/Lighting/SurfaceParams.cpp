/**
 * @file SurfaceParams.cpp
 * @brief Implements surface packing.
 */

#include <Renderer/Lighting/SurfaceParams.hpp>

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

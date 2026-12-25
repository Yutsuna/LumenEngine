/**
 * @file EmitterLights.cpp
 * @brief Implements the sphere lights of the emissive surfaces.
 */

#include <Renderer/Raster/EmitterLights.hpp>

#include <Algo/Sort.hpp>
#include <Maths/Scalar.hpp>
#include <Renderer/Lighting/SurfaceParams.hpp>

/**
 * Private
 */

namespace
{

/** @brief Strength a sphere light is ranked with: what it sends is proportional to its luminance and its disc. */
[[nodiscard]] Lumen::Float32 ComputeStrength ( const Lumen::Raster::FEmitterSphere &InSphere ) noexcept
{
    const Lumen::Float32 Strength = Lumen::Lighting::ComputeLuminance( InSphere.Radiance ) * InSphere.Radius * InSphere.Radius;
    /**
     * INFO: A strength that is not a number counts as none, so that the order stays a strict one.
     */
    return Strength > 0.0F ? Strength : 0.0F;
}

} // namespace

/**
 * Public
 */

Lumen::Raster::FEmitterSphere Lumen::Raster::MakeEmitterSphere ( const Maths::FAabb3f &InBounds,
                                                                 const Maths::FMat4x4f &InWorld,
                                                                 const Maths::FVec3f &InRadiance ) noexcept
{
    const Maths::FVec3f Center      = InBounds.Center();
    const Maths::FVec3f HalfExtent  = InBounds.Extent() * 0.5F;
    const Maths::FVec3f WorldCenter = Maths::TransformPoint( InWorld, Center );
    const Maths::FVec3f Sides[] = { { HalfExtent.X, 0.0F, 0.0F }, { 0.0F, HalfExtent.Y, 0.0F }, { 0.0F, 0.0F, HalfExtent.Z } };

    Float32 Radius = 0.0F;
    for ( const Maths::FVec3f &Side : Sides )
    {
        Radius = Maths::Max( Radius, Maths::TransformDirection( InWorld, Side ).Length() );
    }
    return FEmitterSphere{ .Center = WorldCenter, .Radius = Radius, .Radiance = InRadiance };
}

/* */

Lumen::Raster::FEmitterLightParams Lumen::Raster::SelectEmitterLights ( TVector<FEmitterSphere> &InOutSpheres ) noexcept
{
    for ( USize Index = 0ULL; Index < InOutSpheres.size(); ++Index )
    {
        InOutSpheres[Index].Arrival = static_cast<UInt32>( Index );
    }
    Algo::Sort( InOutSpheres, [] ( const FEmitterSphere &InLeft, const FEmitterSphere &InRight ) noexcept -> Bool
    {
        const Float32 Left  = ComputeStrength( InLeft );
        const Float32 Right = ComputeStrength( InRight );
        return Left != Right ? Left > Right : InLeft.Arrival < InRight.Arrival;
    } );

    FEmitterLightParams Result;
    for ( USize Light = 0ULL; Light < MaxEmitterLights and Light < InOutSpheres.size(); ++Light )
    {
        const FEmitterSphere &Sphere = InOutSpheres[Light];
        if ( ComputeStrength( Sphere ) <= 0.0F )
        {
            break;
        }
        Result.PositionRadius[Light] = Maths::FVec4f{ Sphere.Center.X, Sphere.Center.Y, Sphere.Center.Z, Sphere.Radius };
        Result.Radiance[Light]       = Maths::FVec4f{ Sphere.Radiance.X, Sphere.Radiance.Y, Sphere.Radiance.Z, 0.0F };
    }
    return Result;
}

/**
 * @file EmitterLightsTests.cpp
 * @brief Unit tests of the sphere lights the raster pass makes of the emissive surfaces.
 */

#include <Renderer/Raster/EmitterLights.hpp>

#include <Maths/Matrix.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

/* */

LUMEN_TEST( FEmitterLights, ASphereTakesItsCentreAndRadiusFromTheTransformedBounds )
{
    Maths::FAabb3f Bounds = Maths::FAabb3f::Empty();
    Bounds.Extend( { -1.0F, -2.0F, -1.0F } );
    Bounds.Extend( { 3.0F, 2.0F, 1.0F } );

    const Maths::FMat4x4f World         = Maths::FMat4x4f::Translate( { 0.0F, 5.0F, 0.0F } ) * Maths::FMat4x4f::RotateY( 0.7F );
    const Raster::FEmitterSphere Sphere = Raster::MakeEmitterSphere( Bounds, World, Maths::FVec3f{ 1.0F } );

    LUMEN_CHECK( Maths::IsEqual( Sphere.Radius, 2.0F, 1.0e-4F ) );
    LUMEN_CHECK(
        Maths::IsEqual( ( Sphere.Center - Maths::TransformPoint( World, { 1.0F, 0.0F, 0.0F } ) ).Length(), 0.0F, 1.0e-4F ) );
}

LUMEN_TEST( FEmitterLights, TheStrongestEmittersAreKeptStrongestFirst )
{
    constexpr UInt32 Count = Raster::MaxEmitterLights + 4U;
    TVector<Raster::FEmitterSphere> Spheres;
    for ( UInt32 Index = 0U; Index < Count; ++Index )
    {
        Spheres.push_back( { .Center   = { static_cast<Float32>( Index ), 0.0F, 0.0F },
                             .Radius   = 1.0F,
                             .Radiance = Maths::FVec3f{ static_cast<Float32>( Index + 1U ) } } );
    }

    const Raster::FEmitterLightParams Lights = Raster::SelectEmitterLights( Spheres );
    for ( UInt32 Light = 0U; Light < Raster::MaxEmitterLights; ++Light )
    {
        LUMEN_CHECK_EQ( Lights.PositionRadius[Light].X, static_cast<Float32>( Count - 1U - Light ) );
        LUMEN_CHECK_EQ( Lights.Radiance[Light].X, static_cast<Float32>( Count - Light ) );
    }
}

LUMEN_TEST( FEmitterLights, EqualEmittersKeepTheirOrderAndDarkOnesAreLeftOut )
{
    TVector<Raster::FEmitterSphere> Spheres;
    Spheres.push_back( { .Center = { 1.0F, 0.0F, 0.0F }, .Radius = 1.0F, .Radiance = Maths::FVec3f{ 1.0F } } );
    Spheres.push_back( { .Center = { 2.0F, 0.0F, 0.0F }, .Radius = 1.0F, .Radiance = Maths::FVec3f{ 0.0F } } );
    Spheres.push_back( { .Center = { 3.0F, 0.0F, 0.0F }, .Radius = 1.0F, .Radiance = Maths::FVec3f{ 1.0F } } );

    const Raster::FEmitterLightParams Lights = Raster::SelectEmitterLights( Spheres );
    LUMEN_CHECK_EQ( Lights.PositionRadius[0].X, 1.0F );
    LUMEN_CHECK_EQ( Lights.PositionRadius[1].X, 3.0F );
    LUMEN_CHECK_EQ( Lights.PositionRadius[2].W, 0.0F );
}

} // namespace Lumen

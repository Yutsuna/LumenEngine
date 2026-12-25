/**
 * @file ShadowCascadesTests.cpp
 * @brief Placement of the sun shadow cascades: what they cover, and that they move by whole texels only.
 */

#include <Renderer/Lighting/CameraParams.hpp>
#include <Renderer/Raster/ShadowCascades.hpp>

#include <Maths/Matrix.hpp>
#include <Maths/Scalar.hpp>
#include <Tests/UnitTest.hpp>

#include <cmath>

namespace Lumen
{

namespace
{

    constexpr Float32 NearPlane = 0.1F;

    /* */

    [[nodiscard]] Lighting::FCameraParams MakeCamera ( const Maths::FVec3f &InPosition, const Maths::FVec3f &InForward ) noexcept
    {
        const FRenderCameraRecord Record{
            .ProxyId    = {},
            .View       = Maths::FMat4x4f::LookAt( InPosition, InPosition + InForward, Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
            .Projection = Maths::FMat4x4f::Perspective( 60.0F * Maths::DegToRad<Float32>, 16.0F / 9.0F, NearPlane, 500.0F ),
        };
        return Lighting::ExtractCameraParams( Record, { 1U, 1U, 1U } );
    }

    /* */

    [[nodiscard]] Maths::FVec3f MakeSun () noexcept
    {
        return Maths::FVec3f{ 0.3F, 0.8F, -0.5F }.Normalize();
    }

    /* */

    /** @brief Whether InPoint lies inside the map of a cascade, with the depth of the device. */
    [[nodiscard]] Bool Covers ( const Maths::FMat4x4f &InViewProjection, const Maths::FVec3f &InPoint ) noexcept
    {
        const Maths::FVec4f Clip = InViewProjection * Maths::FVec4f{ InPoint.X, InPoint.Y, InPoint.Z, 1.0F };
        return Maths::Abs( Clip.X ) <= 1.0F and Maths::Abs( Clip.Y ) <= 1.0F and Clip.Z >= 0.0F and Clip.Z <= 1.0F;
    }

} // namespace

LUMEN_TEST( FShadowCascades, ExtractsTheNearPlaneOfAPerspective )
{
    const FRenderCameraRecord Record{
        .ProxyId    = {},
        .View       = Maths::FMat4x4f::Identity(),
        .Projection = Maths::FMat4x4f::Perspective( 1.0F, 1.0F, 0.25F, 90.0F ),
    };
    LUMEN_CHECK( Maths::IsEqual( Lighting::ExtractNearPlane( Record ), 0.25F, 1.0e-4F ) );
    LUMEN_CHECK_TRUE( Lighting::ExtractNearPlane( Lighting::ResolveCamera( FRenderSnapshotView{} ) ) > 0.0F );
}

LUMEN_TEST( FShadowCascades, DisabledShadowsDrawNoMap )
{
    const Raster::FShadowCascades Cascades = Raster::BuildShadowCascades( MakeCamera( {}, { 0.0F, 0.0F, -1.0F } ), NearPlane,
                                                                          MakeSun(), FShadowSettings{ .bEnabled = false } );
    LUMEN_CHECK_EQ( Cascades.Count, 0U );
    LUMEN_CHECK_EQ( Cascades.Params.Cascades[0].W, 0.0F );
}

LUMEN_TEST( FShadowCascades, CoverTheViewUpToTheShadowDistance )
{
    const Lighting::FCameraParams Camera = MakeCamera( { 3.0F, 2.0F, 1.0F }, { 0.6F, -0.2F, -0.7F } );
    const FShadowSettings Settings{ .Distance = 60.0F };
    const Raster::FShadowCascades Cascades = Raster::BuildShadowCascades( Camera, NearPlane, MakeSun(), Settings );
    LUMEN_CHECK_EQ( Cascades.Count, Settings.Cascades );

    const Maths::FVec3f Up = Camera.Right.Cross( Camera.Forward );
    for ( const Float32 Depth : { NearPlane, 1.0F, 5.0F, 20.0F, 59.9F } )
    {
        for ( const Float32 Horizontal : { -1.0F, 1.0F } )
        {
            for ( const Float32 Vertical : { -1.0F, 1.0F } )
            {
                const Maths::FVec3f Corner = Camera.Position + Camera.Forward * Depth +
                                             Camera.Right * ( Horizontal * Depth * Camera.TanHalfFovY * Camera.AspectRatio ) +
                                             Up * ( Vertical * Depth * Camera.TanHalfFovY );
                Bool bCovered              = false;
                for ( UInt32 Index = 0U; Index < Cascades.Count; ++Index )
                {
                    bCovered = bCovered or Covers( Cascades.ViewProjections[Index], Corner );
                }
                LUMEN_CHECK_TRUE( bCovered );
            }
        }
    }
    for ( UInt32 Index = 1U; Index < Cascades.Count; ++Index )
    {
        LUMEN_CHECK_TRUE( Cascades.Params.Cascades[Index].W > Cascades.Params.Cascades[Index - 1U].W );
    }
}

LUMEN_TEST( FShadowCascades, MoveByWholeTexelsAndKeepTheirSize )
{
    const FShadowSettings Settings{};
    const Maths::FVec3f Forward{ 0.0F, -0.3F, -1.0F };
    const Raster::FShadowCascades Start =
        Raster::BuildShadowCascades( MakeCamera( {}, Forward ), NearPlane, MakeSun(), Settings );

    const Float32 HalfTexel = Start.Params.Cascades[0].W / static_cast<Float32>( Settings.Resolution );
    const Raster::FShadowCascades Moved =
        Raster::BuildShadowCascades( MakeCamera( { HalfTexel, 0.0F, 0.0F }, Forward ), NearPlane, MakeSun(), Settings );
    const Raster::FShadowCascades Turned =
        Raster::BuildShadowCascades( MakeCamera( {}, { 1.0F, -0.3F, 0.2F } ), NearPlane, MakeSun(), Settings );

    for ( UInt32 Index = 0U; Index < Start.Count; ++Index )
    {
        const Maths::FVec4f &Before = Start.Params.Cascades[Index];
        const Maths::FVec4f &After  = Moved.Params.Cascades[Index];
        const Float32 Texel         = 2.0F * Before.W / static_cast<Float32>( Settings.Resolution );
        for ( const Float32 Shift : { ( After.X - Before.X ) / Texel, ( After.Y - Before.Y ) / Texel } )
        {
            LUMEN_CHECK( Maths::Abs( Shift - std::round( Shift ) ) < 0.01F );
        }
        LUMEN_CHECK( Maths::IsEqual( After.W, Before.W, Before.W * 1.0e-5F ) );
        LUMEN_CHECK( Maths::IsEqual( Turned.Params.Cascades[Index].W, Before.W, Before.W * 1.0e-4F ) );
    }
}

} // namespace Lumen

/**
 * @file RenderSceneDepthTests.cpp
 * @brief Checks the reversed depth convention: 1 on the near plane, 0 on the far plane, nothing else changed.
 */

#include <Renderer/Frame/RenderSceneDepth.hpp>

#include <Maths/Scalar.hpp>
#include <Maths/Vec.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    constexpr Float32 NearPlane = 0.1F;
    constexpr Float32 FarPlane  = 100.0F;

    /** @brief Position on the screen and depth of a point seen by a camera that looks down -Z. */
    [[nodiscard]] Maths::FVec3f Project ( const Maths::FMat4x4f &InProjection, const Maths::FVec3f &InPoint ) noexcept
    {
        const Maths::FVec4f Clip = InProjection * Maths::FVec4f{ InPoint.X, InPoint.Y, InPoint.Z, 1.0F };
        return { Clip.X / Clip.W, Clip.Y / Clip.W, Clip.Z / Clip.W };
    }

    /** @brief Checks both planes, the order of depths between them, and that the image does not move. */
    void CheckReversed ( const Maths::FMat4x4f &InProjection )
    {
        const Maths::FMat4x4f Device = ToDeviceProjection( InProjection );
        LUMEN_CHECK_TRUE( Maths::Abs( Project( Device, { 0.0F, 0.0F, -NearPlane } ).Z - 1.0F ) < 1.0e-4F );
        LUMEN_CHECK_TRUE( Maths::Abs( Project( Device, { 0.0F, 0.0F, -FarPlane } ).Z - SceneDepthClear ) < 1.0e-4F );

        Float32 Nearer = 1.0F;
        for ( const Float32 Distance : { 0.2F, 1.0F, 10.0F, 50.0F, 90.0F } )
        {
            const Maths::FVec3f Point    = { 0.3F * Distance, -0.2F * Distance, -Distance };
            const Maths::FVec3f Original = Project( InProjection, Point );
            const Maths::FVec3f Reversed = Project( Device, Point );
            LUMEN_CHECK_TRUE( Reversed.Z < Nearer and Reversed.Z > SceneDepthClear );
            LUMEN_CHECK_EQ( Reversed.X, Original.X );
            LUMEN_CHECK_EQ( Reversed.Y, Original.Y );
            Nearer = Reversed.Z;
        }
    }

} // namespace

LUMEN_TEST( FRenderSceneDepth, PerspectiveGivesOneOnTheNearPlaneAndZeroOnTheFarPlane )
{
    CheckReversed( Maths::FMat4x4f::Perspective( 60.0F * Maths::DegToRad<Float32>, 16.0F / 9.0F, NearPlane, FarPlane ) );
}

/* */

LUMEN_TEST( FRenderSceneDepth, OrthographicGivesOneOnTheNearPlaneAndZeroOnTheFarPlane )
{
    CheckReversed( Maths::FMat4x4f::Orthographic( 16.0F, 9.0F, NearPlane, FarPlane ) );
}

/* */

LUMEN_TEST( FRenderSceneDepth, StateKeepsTheNearestSurface )
{
    static_assert( SceneDepthState.Format == ERenderFormat::D32Float );
    static_assert( SceneDepthState.bTest and SceneDepthState.bWrite );
    static_assert( SceneDepthState.Compare == ERenderCompareFunction::GreaterEqual );
    static_assert( SceneDepthClear == 0.0F );
}

} // namespace Lumen

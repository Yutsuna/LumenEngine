/**
 * @file TechniqueParityOpenGLTests.cpp
 * @brief Compares the light the raster and path tracing techniques give to the same scene on the real OpenGL device.
 */

#include <Integration/Frame/OpenGLSceneSession.hpp>

#include <Maths/Scalar.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

#include <cmath>
#include <format>

namespace Lumen
{

using namespace Tests;

/* */

namespace
{

    /** @brief Linear radiance an image shows as InDisplayed: the inverse of ExpectedDisplayColor, for one channel. */
    [[nodiscard]] Float32 ReadRadiance ( const Float32 InDisplayed ) noexcept
    {
        const Float32 Tonemapped =
            InDisplayed <= 0.04045F ? InDisplayed / 12.92F : std::pow( ( InDisplayed + 0.055F ) / 1.055F, 2.4F );
        const Float32 Quadratic = 2.51F - 2.43F * Tonemapped;
        const Float32 Linear    = 0.03F - 0.59F * Tonemapped;
        const Float32 Constant  = -0.14F * Tonemapped;
        return ( Maths::Sqrt( Linear * Linear - 4.0F * Quadratic * Constant ) - Linear ) / ( 2.0F * Quadratic );
    }

    /* */

    /** @brief Mean luminance of the linear radiance over the columns before InLastColumn. */
    [[nodiscard]] Float32 ComputeMeanRadiance ( const TVector<Byte> &InImage, const UInt32 InLastColumn ) noexcept
    {
        Float32 Sum = 0.0F;
        for ( UInt32 Row = 0U; Row < TestExtentSize; ++Row )
        {
            for ( UInt32 Column = 0U; Column < InLastColumn; ++Column )
            {
                const Maths::FVec3f Color = ReadPixelRgb( InImage, Column, Row );
                Sum += Luminance( { ReadRadiance( Color.X ), ReadRadiance( Color.Y ), ReadRadiance( Color.Z ) } );
            }
        }
        return Sum / static_cast<Float32>( TestExtentSize * InLastColumn );
    }

} // namespace

LUMEN_INTEGRATION_TEST( FTechniqueParity_OpenGL, ASunlitFloorIsAsBrightInBothTechniques )
{
    /**
     * INFO: A gray floor and a sphere under a sun at 45 degrees and the sky of the environment. The shadow falls on the right
     *       of the image; the columns compared, on the left, are in full sunlight.
     */
    constexpr UInt32 SunlitColumns = TestExtentSize / 3U;
    constexpr Float32 Tolerance    = 0.05F;

    FScene Scene;
    Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 12.0F ), .Surface = MakeMatteSurface( Maths::FVec3f{ 0.5F } ) } );
    Scene.Objects.push_back( { .Mesh     = MakeSphereMesh( 0.7F ),
                               .Position = { 0.0F, 1.1F, 0.0F },
                               .Surface  = MakeMatteSurface( Maths::FVec3f{ 0.5F } ) } );
    Scene.Camera.Emplace( FSceneCamera{ .Position = { 0.0F, 6.0F, 0.0F } } );
    Scene.Environment = MakeSunEnvironment( { 1.0F, 1.0F, 0.0F }, Maths::FVec3f{ 1.0F } );
    Scene.UniformSky.Reset();

    FSceneSession Raster( Scene, MakeSessionDesc( ERenderTechnique::Raster ) );
    Raster.RenderFrames( 3ULL );
    const Float32 Rasterized = ComputeMeanRadiance( Raster.Finish(), SunlitColumns );
    const Float32 Traced     = ComputeMeanRadiance( RenderPathTracedScene( Scene, { .TargetSamples = 64U } ), SunlitColumns );

    LUMEN_CHECK_TRUE( Traced > 0.05F );
    LUMEN_CHECK_MSG(
        Maths::Abs( Rasterized - Traced ) < Traced * Tolerance,
        std::format( "Mean radiance of the sunlit floor: raster {:.4f}, path tracing {:.4f}.", Rasterized, Traced ) );
}

} // namespace Lumen

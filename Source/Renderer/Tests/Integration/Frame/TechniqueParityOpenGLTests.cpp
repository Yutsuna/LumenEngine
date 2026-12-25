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

    /** @brief Pixels from the first column and row, included, to the last ones, excluded. */
    struct FPixelArea final
    {
        UInt32 FirstColumn = 0U;
        UInt32 LastColumn  = TestExtentSize;
        UInt32 FirstRow    = 0U;
        UInt32 LastRow     = TestExtentSize;
    };

    /* */

    /** @brief Mean luminance of the linear radiance over InArea. */
    [[nodiscard]] Float32 ComputeMeanRadiance ( const TVector<Byte> &InImage, const FPixelArea &InArea ) noexcept
    {
        Float32 Sum = 0.0F;
        for ( UInt32 Row = InArea.FirstRow; Row < InArea.LastRow; ++Row )
        {
            for ( UInt32 Column = InArea.FirstColumn; Column < InArea.LastColumn; ++Column )
            {
                const Maths::FVec3f Color = ReadPixelRgb( InImage, Column, Row );
                Sum += Luminance( { ReadRadiance( Color.X ), ReadRadiance( Color.Y ), ReadRadiance( Color.Z ) } );
            }
        }
        return Sum / static_cast<Float32>( ( InArea.LastRow - InArea.FirstRow ) * ( InArea.LastColumn - InArea.FirstColumn ) );
    }

    /* */

    /** @brief Image InScene settles on in raster. */
    [[nodiscard]] TVector<Byte> RenderRasterizedScene ( const FScene &InScene )
    {
        FSceneSession Session( InScene, MakeSessionDesc( ERenderTechnique::Raster ) );
        Session.RenderFrames( 3ULL );
        return Session.Finish();
    }

} // namespace

LUMEN_INTEGRATION_TEST( FTechniqueParity_OpenGL, ASunlitFloorIsAsBrightInBothTechniques )
{
    /**
     * INFO: A gray floor and a sphere under a sun at 45 degrees and the sky of the environment. The shadow falls on the right
     *       of the image; the columns compared, on the left, are in full sunlight.
     */
    constexpr FPixelArea Sunlit{ .LastColumn = TestExtentSize / 3U };
    constexpr Float32 Tolerance = 0.05F;

    FScene Scene;
    Scene.Objects.push_back( { .Mesh = MakePlaneMesh( 12.0F ), .Surface = MakeMatteSurface( Maths::FVec3f{ 0.5F } ) } );
    Scene.Objects.push_back( { .Mesh     = MakeSphereMesh( 0.7F ),
                               .Position = { 0.0F, 1.1F, 0.0F },
                               .Surface  = MakeMatteSurface( Maths::FVec3f{ 0.5F } ) } );
    Scene.Camera.Emplace( FSceneCamera{ .Position = { 0.0F, 6.0F, 0.0F } } );
    Scene.Environment = MakeSunEnvironment( { 1.0F, 1.0F, 0.0F }, Maths::FVec3f{ 1.0F } );
    Scene.UniformSky.Reset();

    const Float32 Rasterized = ComputeMeanRadiance( RenderRasterizedScene( Scene ), Sunlit );
    const Float32 Traced     = ComputeMeanRadiance( RenderPathTracedScene( Scene, { .TargetSamples = 64U } ), Sunlit );

    LUMEN_CHECK_TRUE( Traced > 0.05F );
    LUMEN_CHECK_MSG(
        Maths::Abs( Rasterized - Traced ) < Traced * Tolerance,
        std::format( "Mean radiance of the sunlit floor: raster {:.4f}, path tracing {:.4f}.", Rasterized, Traced ) );
}

/* */

LUMEN_INTEGRATION_TEST( FTechniqueParity_OpenGL, TheCloudsShadeTheSameGroundInBothTechniques )
{
    /**
     * INFO: A floor of 190 meters crossed by the edge of a cloud shadow, seen from above, on the ground then 500 meters
     *       higher: under an oblique sun the shadow lies elsewhere at each height. The image is compared area by area.
     */
    constexpr UInt32 AreaSide     = TestExtentSize / 8U;
    constexpr Float32 EyeHeight   = 95.0F;
    constexpr Float32 Tolerance   = 0.1F;
    constexpr Float32 LeastSpread = 0.3F;

    for ( const Float32 GroundHeight : { 0.0F, 500.0F } )
    {
        FScene Scene;
        Scene.Objects.push_back( { .Mesh     = MakePlaneMesh( EyeHeight ),
                                   .Position = { 0.0F, GroundHeight, 0.0F },
                                   .Surface  = MakeMatteSurface( Maths::FVec3f{ 0.5F } ) } );
        Scene.Camera.Emplace( FSceneCamera{ .Position    = { 0.0F, GroundHeight + EyeHeight, 0.0F },
                                            .Target      = { 0.0F, GroundHeight, 0.01F },
                                            .FieldOfView = 90.0F } );
        Scene.Environment                 = MakeSunEnvironment( { 1.0F, 0.6F, 0.3F }, Maths::FVec3f{ 1.0F } );
        Scene.Environment.CloudCoverage   = 0.4F;
        Scene.Environment.CloudWindOffset = 500.0F; /**< Brings the edge into view at both heights. */
        Scene.UniformSky.Reset();

        const TVector<Byte> Rasterized = RenderRasterizedScene( Scene );
        const TVector<Byte> Traced     = RenderPathTracedScene( Scene, { .TargetSamples = 64U } );

        Float32 Darkest    = ComputeMeanRadiance( Traced, {} );
        Float32 Brightest  = Darkest;
        Float32 Difference = 0.0F;
        for ( UInt32 Row = 0U; Row < TestExtentSize; Row += AreaSide )
        {
            for ( UInt32 Column = 0U; Column < TestExtentSize; Column += AreaSide )
            {
                const FPixelArea Area{ Column, Column + AreaSide, Row, Row + AreaSide };
                const Float32 Expected = ComputeMeanRadiance( Traced, Area );
                Darkest                = Maths::Min( Darkest, Expected );
                Brightest              = Maths::Max( Brightest, Expected );
                Difference = Maths::Max( Difference, Maths::Abs( ComputeMeanRadiance( Rasterized, Area ) - Expected ) );
            }
        }
        LUMEN_CHECK_TRUE( Brightest - Darkest > LeastSpread * Brightest );
        LUMEN_CHECK_MSG( Difference < Tolerance * Brightest,
                         std::format( "Ground at {} m: an area differs by {:.4f}, the brightest one being {:.4f}.", GroundHeight,
                                      Difference, Brightest ) );
    }
}

} // namespace Lumen

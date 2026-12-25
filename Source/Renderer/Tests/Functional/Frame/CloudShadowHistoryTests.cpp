/**
 * @file CloudShadowHistoryTests.cpp
 * @brief Weights the shadow of the clouds follows the light with, and when it is baked again.
 */

#include <Renderer/Raster/CloudShadowHistory.hpp>

#include <Templates/Optional.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    constexpr UInt32 Images     = 8U;
    constexpr Float32 NewWeight = 1.0F / static_cast<Float32>( Images );

    /* */

    /** @brief Draws one image lit by InGeneration and returns the weight of its bake; 0 when it bakes nothing. */
    [[nodiscard]] Float32
    DrawImage ( Raster::FCloudShadowHistory &InOutHistory, const UInt64 InGeneration, const UInt32 InImages = Images ) noexcept
    {
        const Float32 Weight = InOutHistory.Begin( InGeneration, InImages ).ValueOr( 0.0F );
        InOutHistory.Commit();
        return Weight;
    }

} // namespace

LUMEN_TEST( FCloudShadowHistory, TheFirstShadowIsExactThenBakedOnlyWhenTheLightChanges )
{
    Raster::FCloudShadowHistory History;
    LUMEN_CHECK_EQ( DrawImage( History, 1ULL ), 1.0F );
    LUMEN_CHECK_EQ( DrawImage( History, 1ULL ), 0.0F );
    LUMEN_CHECK_EQ( DrawImage( History, 2ULL ), NewWeight );
}

LUMEN_TEST( FCloudShadowHistory, NoImageWeighsMoreWhileTheLightKeepsChanging )
{
    Raster::FCloudShadowHistory History;
    LUMEN_CHECK_EQ( DrawImage( History, 1ULL ), 1.0F );
    for ( UInt64 Generation = 2ULL; Generation < 200ULL; ++Generation )
    {
        LUMEN_CHECK_EQ( DrawImage( History, Generation ), NewWeight );
    }
}

LUMEN_TEST( FCloudShadowHistory, OnceTheLightIsStillTheExactShadowReplacesAnInvisiblePast )
{
    Raster::FCloudShadowHistory History;
    LUMEN_CHECK_EQ( DrawImage( History, 1ULL ), 1.0F );

    Float32 PastShare = 1.0F;
    Float32 Weight    = DrawImage( History, 2ULL );
    while ( Weight < 1.0F )
    {
        LUMEN_CHECK_EQ( Weight, NewWeight );
        PastShare *= 1.0F - Weight;
        Weight = DrawImage( History, 2ULL );
    }
    LUMEN_CHECK_TRUE( PastShare * ( 1.0F - NewWeight ) < 1.0F / 256.0F );
    LUMEN_CHECK_EQ( DrawImage( History, 2ULL ), 0.0F );
}

LUMEN_TEST( FCloudShadowHistory, AnImageThatIsNotSubmittedChangesNothing )
{
    Raster::FCloudShadowHistory History;
    LUMEN_CHECK_EQ( *History.Begin( 1ULL, Images ), 1.0F );
    LUMEN_CHECK_EQ( *History.Begin( 1ULL, Images ), 1.0F );
    History.Commit();
    History.Commit();
    LUMEN_CHECK_FALSE( History.Begin( 1ULL, Images ).HasValue() );

    LUMEN_CHECK_EQ( *History.Begin( 2ULL, Images ), NewWeight );
    LUMEN_CHECK_FALSE( History.Begin( 1ULL, Images ).HasValue() );
}

LUMEN_TEST( FCloudShadowHistory, OneImageOrAResetGivesTheExactShadowAtOnce )
{
    Raster::FCloudShadowHistory History;
    LUMEN_CHECK_EQ( DrawImage( History, 1ULL, 1U ), 1.0F );
    LUMEN_CHECK_EQ( DrawImage( History, 2ULL, 1U ), 1.0F );
    LUMEN_CHECK_EQ( DrawImage( History, 2ULL, 1U ), 0.0F );

    History.Reset();
    LUMEN_CHECK_EQ( DrawImage( History, 2ULL ), 1.0F );
}

} // namespace Lumen

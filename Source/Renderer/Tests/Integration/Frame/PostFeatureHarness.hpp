/**
 * @file PostFeatureHarness.hpp
 * @brief Describes post features, and returns the image one of them draws on a real device.
 */

#pragma once

#include <Integration/Frame/OpenGLSceneSession.hpp>

#include <Templates/Array.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

/** @brief Width and height of the images the tests read back. */
inline constexpr UInt32 FeatureImageSide = Tests::TestExtentSize;

[[nodiscard]] inline FRenderPostFeature
MakePost ( const FStringView InName, const Int32 InOrder, const TSharedPtr<IRenderFeature> &InFeature )
{
    return { .Name = FString( InName ), .Order = InOrder, .Feature = InFeature };
}

/**
 * @struct FFeatureImage
 * @brief RGBA8 texels of a square image of FeatureImageSide pixels.
 */
struct FFeatureImage final
{
    /** @brief Channel InChannel of one pixel, from 0 to 255. */
    [[nodiscard]] UInt32 At ( const USize InX, const USize InY, const USize InChannel ) const
    {
        return static_cast<UInt32>( Texels.at( ( InY * FeatureImageSide + InX ) * 4ULL + InChannel ) );
    }

    /** @brief Whether the color of one pixel is within a rounding step of the given one. */
    [[nodiscard]] Bool Shows ( const USize InX, const USize InY, const TArray<UInt32, 3U> &InColor ) const
    {
        for ( USize Channel = 0ULL; Channel < InColor.size(); ++Channel )
        {
            const UInt32 Value = At( InX, InY, Channel );
            if ( Value + 1U < InColor[Channel] or Value > InColor[Channel] + 1U )
            {
                return false;
            }
        }
        return true;
    }

    TVector<Byte> Texels;
};

/** @brief Draws a single post feature over an empty black scene on the OpenGL device; fails the test when any step does. */
[[nodiscard]] inline FFeatureImage RenderWithPostFeature ( const TSharedPtr<IRenderFeature> &InFeature )
{
    Tests::FScene Scene;
    Scene.Camera.Reset();
    FRendererDesc Desc;
    Desc.PostFeatures.push_back( MakePost( "Feature", 0, InFeature ) );

    Tests::FSceneSession Session( Scene, Desc );
    Session.RenderFrames( 1ULL );
    return { .Texels = Session.Finish() };
}

} // namespace Lumen

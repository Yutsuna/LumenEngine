/**
 * @file PostFeatureHarness.hpp
 * @brief Starts a renderer around post features, and returns the image one of them draws on a real device.
 */

#pragma once

#include <Renderer/Backend/StartWithTestDevice.hpp>
#include <Renderer/Execution/Renderer.hpp>

#include <HAL/PlatformTime.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHIOpenGL/RHIOpenGLModule.hpp>
#include <Rendering/RenderSnapshotStream.hpp>
#include <Rendering/SceneExtractor.hpp>
#include <Templates/Array.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

/** @brief Width and height of the images the tests read back. */
inline constexpr UInt32 FeatureImageSide = 64U;

[[nodiscard]] inline FRendererDesc
MakeDesc ( FRenderSnapshotStream &InStream, const ERendererBackend InBackend, const UInt32 InSize )
{
    FRendererDesc Desc;
    Desc.SnapshotStream  = &InStream;
    Desc.Extent          = { InSize, InSize, 1U };
    Desc.Backend         = InBackend;
    Desc.CommandCapacity = 16ULL;
    Desc.ProxyCapacity   = 1ULL;
    Desc.AssetCapacity   = 1ULL;
    return Desc;
}

inline void RequestFrame ( FRenderer &InRenderer )
{
    const Float64 Deadline = HAL::FPlatformTime::Seconds() + 2.0;
    while ( HAL::FPlatformTime::Seconds() < Deadline )
    {
        if ( InRenderer.RequestRender( 1ULL ) )
        {
            return;
        }
        HAL::FPlatformTime::Sleep( 0.001 );
    }
    LUMEN_CHECK_MSG( false, "The post feature frame was never accepted" );
}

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

/** @brief Draws one frame with a single post feature on the OpenGL device; fails the test when any step does. */
[[nodiscard]] inline FFeatureImage RenderWithPostFeature ( const TSharedPtr<IRenderFeature> &InFeature )
{
    const auto Module = RHIOpenGL::CreateRHIOpenGLModule();
    LUMEN_CHECK_HAS_VALUE( Module );
    const auto Device = ( *Module )->CreateDevice( RHI::FRHIDeviceDesc{} );
    LUMEN_CHECK_HAS_VALUE( Device );

    FRenderSnapshotStream Stream( { .TransformCapacity = 1ULL } );
    FSceneExtractor Extractor( Stream );
    LUMEN_CHECK_HAS_VALUE( Extractor.Publish( { .WorldId = 92006ULL, .FrameIndex = 1ULL } ) );

    FRendererDesc Desc = MakeDesc( Stream, ERendererBackend::OpenGL, FeatureImageSide );
    Desc.Readback      = { static_cast<USize>( FeatureImageSide ) * FeatureImageSide * 4ULL };
    Desc.PostFeatures.push_back( MakePost( "Feature", 0, InFeature ) );

    FRenderer Renderer;
    const auto Started = StartWithTestDevice( Renderer, *Device, Desc );
    LUMEN_CHECK_MSG( Started.HasValue(), Started ? "" : Started.Error().Message.c_str() );
    RequestFrame( Renderer );
    const Float64 Deadline = HAL::FPlatformTime::Seconds() + 3.0;
    while ( HAL::FPlatformTime::Seconds() < Deadline )
    {
        Renderer.SwapStatusBuffers();
        if ( Renderer.GetStatus().ReadbackByteCount > 0ULL or Renderer.GetStatus().Result == ERenderFrameResult::RHIError )
        {
            break;
        }
        HAL::FPlatformTime::Sleep( 0.001 );
    }
    Renderer.RequestStop();
    Renderer.Join();
    if ( const TOptional<FRendererError> &Error = Renderer.GetLastError() )
    {
        LUMEN_CHECK_MSG( false, Error->Message.c_str() );
    }

    const auto Readback = Renderer.GetReadbackData();
    LUMEN_CHECK_HAS_VALUE( Readback );
    return { .Texels = TVector<Byte>( Readback->begin(), Readback->end() ) };
}

} // namespace Lumen

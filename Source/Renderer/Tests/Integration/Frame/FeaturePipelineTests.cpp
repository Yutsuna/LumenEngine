/**
 * @file FeaturePipelineTests.cpp
 * @brief Real-device proof of the pipeline state features control: depth, instancing, culling, blending and comparison.
 */

#include <Integration/Frame/InstancedPassesFeature.hpp>
#include <Integration/Frame/PostFeatureHarness.hpp>

#include <Renderer/Backend/RenderFeatureHost.hpp>

#include <Device/RHIConformanceDeviceFactory.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    using FPass      = FInstancedPassesFeature::FPass;
    using FRectangle = FInstancedPassesFeature::FRectangle;

    constexpr FRectangle NearRed{ .Depth = 0.9F, .Color = { 1.0F, 0.0F, 0.0F, 1.0F } };
    constexpr FRectangle FarGreen{ .Depth = 0.2F, .Color = { 0.0F, 1.0F, 0.0F, 1.0F } };

    constexpr TArray<UInt32, 3U> Red{ 255U, 0U, 0U };
    constexpr TArray<UInt32, 3U> Green{ 0U, 255U, 0U };
    constexpr TArray<UInt32, 3U> Black{ 0U, 0U, 0U };

    constexpr USize Middle = FeatureImageSide / 2U;
    constexpr USize Left   = FeatureImageSide / 4U;
    constexpr USize Right  = Left * 3U;

    [[nodiscard]] FFeatureImage Draw ( TVector<FPass> InPasses )
    {
        const TSharedPtr<FInstancedPassesFeature> Feature = MakeShared<FInstancedPassesFeature>( std::move( InPasses ) );
        return RenderWithPostFeature( StaticCastSharedPtr<IRenderFeature>( Feature ) );
    }

} // namespace

LUMEN_INTEGRATION_TEST( FFeaturePipeline_OpenGL, WithoutDepthTheLastInstanceCoversTheOthers )
{
    LUMEN_CHECK_TRUE( Draw( { { .Rectangles = { NearRed, FarGreen } } } ).Shows( Middle, Middle, Green ) );
}

/* */

LUMEN_INTEGRATION_TEST( FFeaturePipeline_OpenGL, SceneDepthKeepsTheNearestInstanceInAnyOrder )
{
    LUMEN_CHECK_TRUE(
        Draw( { { .Rectangles = { NearRed, FarGreen }, .Depth = SceneDepthState } } ).Shows( Middle, Middle, Red ) );
    LUMEN_CHECK_TRUE(
        Draw( { { .Rectangles = { FarGreen, NearRed }, .Depth = SceneDepthState } } ).Shows( Middle, Middle, Red ) );
}

/* */

LUMEN_INTEGRATION_TEST( FFeaturePipeline_OpenGL, ALaterPassTestsTheDepthOfTheFirstWithoutChangingIt )
{
    FRectangle LeftRed  = NearRed;
    LeftRed.Center[0]   = -0.5F;
    LeftRed.HalfSize[0] = 0.5F;

    FRenderDepthState ReadOnly = SceneDepthState;
    ReadOnly.bWrite            = false;

    const FFeatureImage Image =
        Draw( { { .Rectangles = { LeftRed }, .Depth = SceneDepthState }, { .Rectangles = { FarGreen }, .Depth = ReadOnly } } );
    LUMEN_CHECK_TRUE( Image.Shows( Left, Middle, Red ) );
    LUMEN_CHECK_TRUE( Image.Shows( Right, Middle, Green ) );
}

/* */

LUMEN_INTEGRATION_TEST( FFeaturePipeline_OpenGL, ComparisonSamplerReadsTheDepthOfAnEarlierPass )
{
    /** NOTE: The left half holds a surface in front of the compared depth, the right half the cleared far plane. */
    FRectangle LeftOccluder  = NearRed;
    LeftOccluder.Center[0]   = -0.5F;
    LeftOccluder.HalfSize[0] = 0.5F;

    const FFeatureImage Image = Draw(
        { { .Rectangles = { LeftOccluder }, .Depth = SceneDepthState }, { .Rectangles = { FarGreen }, .bSamplesDepth = true } } );
    LUMEN_CHECK_TRUE( Image.Shows( Left, Middle, Black ) );
    LUMEN_CHECK_TRUE( Image.Shows( Right, Middle, Green ) );
}

/* */

LUMEN_INTEGRATION_TEST( FFeaturePipeline_OpenGL, CullingFollowsTheFrontFace )
{
    const auto IsDrawn = [] ( const FRenderRasterizerState &InRasterizer ) -> Bool
    {
        return Draw( { { .Rectangles = { NearRed }, .Rasterizer = InRasterizer } } ).Shows( Middle, Middle, Red );
    };
    LUMEN_CHECK_TRUE( IsDrawn( {} ) );
    LUMEN_CHECK_TRUE( IsDrawn( { .Cull = ERenderCullMode::Back } ) );
    LUMEN_CHECK_FALSE( IsDrawn( { .Cull = ERenderCullMode::Front } ) );
    LUMEN_CHECK_FALSE( IsDrawn( { .Cull = ERenderCullMode::Back, .FrontFace = ERenderFrontFace::Clockwise } ) );
}

/* */

LUMEN_INTEGRATION_TEST( FFeaturePipeline_OpenGL, BlendOperationsAndWriteMaskApply )
{
    const TVector<FRectangle> Rectangles = { { .Color = { 0.6F, 0.2F, 0.0F, 1.0F } }, { .Color = { 0.2F, 0.4F, 1.0F, 1.0F } } };

    LUMEN_CHECK_TRUE( Draw( { { .Rectangles = Rectangles, .Blend = FRenderBlendState::Additive() } } )
                          .Shows( Middle, Middle, { 204U, 153U, 255U } ) );
    LUMEN_CHECK_TRUE( Draw( { { .Rectangles = Rectangles, .Blend = { .bEnabled = true, .ColorOp = ERenderBlendOp::Max } } } )
                          .Shows( Middle, Middle, { 153U, 102U, 255U } ) );
    LUMEN_CHECK_TRUE( Draw( { { .Rectangles = Rectangles, .Blend = { .WriteMask = ERenderColorWrite::Green } } } )
                          .Shows( Middle, Middle, { 0U, 102U, 0U } ) );
}

/* */

LUMEN_INTEGRATION_TEST( FFeaturePipeline_Null, InvalidDescriptionsAreRefused )
{
    const auto Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice( false );
    LUMEN_CHECK_HAS_VALUE( Device );
    FRenderFeatureHost Host( *Device, true, "Null" );

    constexpr FRenderExtent3D Extent{ 4U, 4U, 1U };
    const auto Depth = Host.CreateTexture( { .Extent = Extent, .Format = ERenderFormat::D32Float } );
    const auto Color = Host.CreateTexture( { .Extent = Extent, .Format = ERenderFormat::RGBA8Unorm } );
    LUMEN_CHECK_HAS_VALUE( Depth );
    LUMEN_CHECK_HAS_VALUE( Color );
    LUMEN_CHECK_HAS_ERROR( Host.CreateTexture( { .Extent = Extent, .Format = ERenderFormat::Unknown } ) );
    LUMEN_CHECK_HAS_ERROR( Host.CreateBuffer( { .Size = 4ULL, .Usage = ERenderBufferUsage::None } ) );

    const TArray<Byte, 64U> Texels{};
    LUMEN_CHECK_HAS_VALUE( Host.WriteTexture( *Color, { Texels.data(), Texels.size() } ) );
    const auto Written = Host.WriteTexture( *Depth, { Texels.data(), Texels.size() } );
    LUMEN_CHECK_HAS_ERROR( Written );
    LUMEN_CHECK_TRUE( Written.Error().Code == ERenderExtensionErrorCode::InvalidDesc );

    const auto Builder = Host.CreateFrameBuilder(
        { .PassCount = 1U, .ResourceCount = 1U, .ReadCountPerPass = 1U, .WriteCountPerPass = 1U, .TransitionCount = 4U } );
    const auto Imported = Builder->Import( *Depth );
    const auto Pass     = Builder->AddPass( true );
    LUMEN_CHECK_HAS_VALUE( Imported );
    LUMEN_CHECK_HAS_VALUE( Pass );
    LUMEN_CHECK_HAS_ERROR( Builder->Read( *Pass, *Imported, ERenderResourceState::DepthWrite ) );
    LUMEN_CHECK_HAS_ERROR( Builder->Read( *Pass, *Imported, ERenderResourceState::Present ) );
    LUMEN_CHECK_HAS_ERROR( Builder->Write( *Pass, *Imported, ERenderResourceState::DepthRead ) );
    LUMEN_CHECK_HAS_ERROR( Builder->Write( *Pass, *Imported, ERenderResourceState::ShaderResource ) );
    LUMEN_CHECK_HAS_VALUE( Builder->Write( *Pass, *Imported, ERenderResourceState::DepthWrite ) );
}

} // namespace Lumen

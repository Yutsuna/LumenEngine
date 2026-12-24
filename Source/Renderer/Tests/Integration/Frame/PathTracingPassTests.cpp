/**
 * @file PathTracingPassTests.cpp
 * @brief Deterministic Null-backend coverage of the path tracing pass, sample counts and validation gates.
 */

#include <Renderer/Backend/StartWithTestDevice.hpp>
#include <Renderer/Execution/Renderer.hpp>
#include <Renderer/Execution/RendererSession.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>

#include <Integration/Frame/MinimalFrameExtension.hpp>

#include <Device/RHIConformanceDeviceFactory.hpp>
#include <HAL/PlatformTime.hpp>
#include <Rendering/RenderSnapshotStream.hpp>
#include <Rendering/SceneExtractor.hpp>
#include <Templates/Array.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    constexpr UInt64 PathTracingTestWorldId = 94001ULL;
    constexpr FRenderGeometryId FloorGeometryId{ 1ULL };
    constexpr FRenderMaterialId FloorMaterialId{ 2ULL };
    constexpr FRenderProxyId FloorProxyId{ 3ULL };
    constexpr FRenderProxyId CameraProxyId{ 4ULL };

    [[nodiscard]] FRenderPathTracingShaderSet MakeNullPathTracingShaders () noexcept
    {
        /**
         * INFO: The Null device consumes opaque tokens, not real GLSL: one byte per stage,
         *       the pinned frame-block size and the scene buffer slots declared by the
         *       path tracing contract (ShaderCompiler's loader fills the same fields).
         */
        FRenderPathTracingShaderSet Shaders;
        Shaders.VertexBytecode       = { Byte{ 1U } };
        Shaders.PresentPixelBytecode = { Byte{ 1U } };
        Shaders.KernelBytecode.fill( { Byte{ 1U } } );
        Shaders.Format              = ERenderShaderFormat::Null;
        Shaders.InlineConstantBytes = FRenderPathTracingShaderSet::ExpectedInlineConstantBytes;
        for ( UInt32 Slot = 0U; Slot < FRenderPathTracingShaderSet::ExpectedSceneBufferCount; ++Slot )
        {
            Shaders.SceneBufferSlots.push_back( Slot );
        }
        return Shaders;
    }

    /** Draws and dispatches of each kind of frame with the default settings: the last one always shows the image. */
    constexpr UInt64 CoarsePassCount   = FPathTracingDenoiseSettings{}.PassCount;
    constexpr UInt64 IdleFrameDraws    = 1ULL;
    constexpr UInt64 SettledFrameDraws = 2ULL + CoarsePassCount + IdleFrameDraws;
    constexpr UInt64 MovingFrameDraws  = 2ULL + CoarsePassCount + 1ULL + IdleFrameDraws;
    constexpr UInt64 FullFrameDraws    = PathTracing::SlotCount * ( 3ULL + CoarsePassCount ) + 1ULL + IdleFrameDraws;
    /** The first frame of a pass also bakes the cloud noise. */
    constexpr UInt64 FirstFrameDraws = 1ULL + FullFrameDraws;

    [[nodiscard]] TArray<Maths::FVec3f, 4U> MakeFloorPositions () noexcept
    {
        return {
            Maths::FVec3f{ -4.0F, 0.0F, -4.0F },
            Maths::FVec3f{ 4.0F, 0.0F, -4.0F },
            Maths::FVec3f{ 4.0F, 0.0F, 4.0F },
            Maths::FVec3f{ -4.0F, 0.0F, 4.0F },
        };
    }

    [[nodiscard]] TArray<Maths::FVec3f, 4U> MakeFloorNormals () noexcept
    {
        return {
            Maths::FVec3f{ 0.0F, 1.0F, 0.0F },
            Maths::FVec3f{ 0.0F, 1.0F, 0.0F },
            Maths::FVec3f{ 0.0F, 1.0F, 0.0F },
            Maths::FVec3f{ 0.0F, 1.0F, 0.0F },
        };
    }

    [[nodiscard]] TArray<UInt32, 6U> MakeFloorIndices () noexcept
    {
        return { 0U, 2U, 1U, 0U, 3U, 2U };
    }

    [[nodiscard]] Bool
    PublishScene ( FSceneExtractor &InExtractor, const UInt64 InFrameIndex, const Maths::FVec3f &InEye ) noexcept
    {
        const TArray<FRenderTransformRecord, 2U> Transforms{
            FRenderTransformRecord{ .ProxyId = CameraProxyId, .Flags = ERenderTransformFlags::Visible },
            FRenderTransformRecord{ .ProxyId = FloorProxyId, .Flags = ERenderTransformFlags::Visible },
        };
        const FRenderMeshRecord Mesh{
            .ProxyId        = FloorProxyId,
            .GeometryId     = FloorGeometryId,
            .MaterialId     = FloorMaterialId,
            .TransformIndex = 1ULL,
            .Flags          = ERenderMeshFlags::Visible,
        };
        const FRenderCameraRecord Camera{
            .ProxyId    = CameraProxyId,
            .View       = Maths::FMat4x4f::LookAt( InEye, Maths::FVec3f{ 0.0F, 0.0F, 0.0F }, Maths::FVec3f{ 0.0F, 1.0F, 0.0F } ),
            .Projection = Maths::FMat4x4f::Perspective( 1.0F, 1.0F, 0.1F, 100.0F ),
            .Flags      = ERenderCameraFlags::Active,
        };
        return InExtractor
            .Publish( { .WorldId    = PathTracingTestWorldId,
                        .FrameIndex = InFrameIndex,
                        .Transforms = TSpan<const FRenderTransformRecord>{ Transforms.data(), Transforms.size() },
                        .Meshes     = TSpan<const FRenderMeshRecord>{ &Mesh, 1ULL },
                        .Cameras    = TSpan<const FRenderCameraRecord>{ &Camera, 1ULL } } )
            .HasValue();
    }

    void RenderOneFrameAndWait ( FRenderer &InRenderer, const UInt64 InFrameIndex )
    {
        const Float64 Deadline = HAL::FPlatformTime::Seconds() + 3.0;
        while ( HAL::FPlatformTime::Seconds() < Deadline )
        {
            if ( InRenderer.RequestRender( InFrameIndex ).HasValue() )
            {
                break;
            }
            InRenderer.SwapStatusBuffers();
            HAL::FPlatformTime::Sleep( 0.001 );
        }
        while ( HAL::FPlatformTime::Seconds() < Deadline )
        {
            InRenderer.SwapStatusBuffers();
            const FRenderFrameStatus &Status = InRenderer.GetStatus();
            if ( Status.LastConsumedFrame >= InFrameIndex and Status.LastSubmittedTimeline > 0ULL )
            {
                return;
            }
            if ( Status.Result == ERenderFrameResult::RHIError or Status.Result == ERenderFrameResult::GraphError or
                 Status.Result == ERenderFrameResult::CapacityExceeded )
            {
                return;
            }
            HAL::FPlatformTime::Sleep( 0.001 );
        }
        LUMEN_CHECK_MSG( false, "Path tracing frame did not complete in time." );
    }

    [[nodiscard]] FRenderShaderSet MakeNullRasterShaders () noexcept
    {
        return FRenderShaderSet{ .VertexBytecode   = { Byte{ 1U } },
                                 .PixelBytecode    = { Byte{ 1U } },
                                 .VertexEntryPoint = "main",
                                 .PixelEntryPoint  = "main",
                                 .Format           = ERenderShaderFormat::Null };
    }

    /**
     * @brief Everything a technique switch test needs: the floor scene, a started renderer and a frame pump.
     */
    struct FSwitchFixture final
    {
        FRenderSnapshotStream Stream{
            { .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 8ULL, .LightCapacity = 8ULL } };
        FSceneExtractor Extractor{ Stream };
        FRenderer Renderer;
        FRenderExtent3D Extent{ 32U, 32U, 1U };
        FRenderSettings Settings{ .PathTracing = { .MaxBounces = 4U, .TargetSamples = 0U } };
        UInt64 NextFrame     = 1ULL;
        UInt64 PreviousDraws = 0ULL;

        [[nodiscard]] Bool Start ( const TSharedRef<RHI::IRHIDevice> &InDevice,
                                   const ERenderTechnique InTechnique,
                                   const ERenderTechniqueMask InAllowed,
                                   const FRenderPathTracingShaderSet &InPathTracingShaders,
                                   const TSharedPtr<IRenderFeature> &InFeature = {} ) noexcept
        {
            if ( not PublishScene( Extractor, NextFrame, Maths::FVec3f{ 0.0F, 3.0F, 4.0F } ) )
            {
                return false;
            }
            const auto Positions = MakeFloorPositions();
            const auto Normals   = MakeFloorNormals();
            const auto Indices   = MakeFloorIndices();
            if ( not Renderer
                         .RegisterGeometry( { .Id        = FloorGeometryId,
                                              .Positions = { Positions.data(), Positions.size() },
                                              .Normals   = { Normals.data(), Normals.size() },
                                              .Indices   = { Indices.data(), Indices.size() } } )
                         .HasValue() or
                 not Renderer
                         .RegisterMaterial( { .Id      = FloorMaterialId,
                                              .Shaders = {},
                                              .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{
                                                  .BaseColor = Maths::FVec3f{ 0.75F }, .Roughness = 0.9F } } } )
                         .HasValue() )
            {
                return false;
            }

            const FRendererDesc Desc{
                .SnapshotStream     = &Stream,
                .Extent             = Extent,
                .NativeWindow       = {},
                .Backend            = ERendererBackend::Null,
                .CommandCapacity    = 64ULL,
                .Shaders            = MakeNullRasterShaders(),
                .Technique          = InTechnique,
                .Settings           = Settings,
                .ProxyCapacity      = 16ULL,
                .AssetCapacity      = 8ULL,
                .Readback           = { static_cast<UInt64>( Extent.Width ) * Extent.Height * 4ULL },
                .Feature            = InFeature,
                .PathTracingShaders = InPathTracingShaders,
                .AllowedTechniques  = InAllowed,
            };
            return StartWithTestDevice( Renderer, InDevice, Desc ).HasValue();
        }

        /** @brief Renders one frame and returns the draws it issued (status counters accumulate). */
        [[nodiscard]] UInt64 RenderFrame () noexcept
        {
            RenderOneFrameAndWait( Renderer, ++NextFrame );
            Renderer.SwapStatusBuffers();
            const UInt64 Draws = Renderer.GetStatus().DrawCallCount - PreviousDraws;
            PreviousDraws      = Renderer.GetStatus().DrawCallCount;
            return Draws;
        }
    };

} // namespace

LUMEN_INTEGRATION_TEST( FPathTracingPass_Null, RejectsInvalidSettingsAndEnvironmentBeforeAndAfterStart )
{
    RHI::Tests::IRHIConformanceDeviceFactory &Factory = RHI::Tests::GetRHIConformanceDeviceFactory();
    const auto DeviceResult                           = Factory.CreateDevice( false );
    LUMEN_CHECK_HAS_VALUE( DeviceResult );
    if ( not DeviceResult )
    {
        return;
    }

    FRenderSnapshotStream Stream(
        { .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 8ULL, .LightCapacity = 8ULL } );
    FSceneExtractor Extractor( Stream );
    LUMEN_CHECK_TRUE( PublishScene( Extractor, 1ULL, Maths::FVec3f{ 0.0F, 3.0F, 4.0F } ) );

    FRenderer BadBouncesRenderer;
    FRendererDesc BadBouncesDesc{
        .SnapshotStream     = &Stream,
        .Extent             = { 32U, 32U, 1U },
        .NativeWindow       = {},
        .Backend            = ERendererBackend::Null,
        .CommandCapacity    = 64ULL,
        .Shaders            = {},
        .Technique          = ERenderTechnique::PathTracing,
        .Settings           = { .PathTracing = { .MaxBounces = 0U, .TargetSamples = 0U, .bAccumulate = false } },
        .ProxyCapacity      = 16ULL,
        .AssetCapacity      = 8ULL,
        .Readback           = {},
        .Feature            = {},
        .PathTracingShaders = MakeNullPathTracingShaders(),
    };
    const auto BadStart = StartWithTestDevice( BadBouncesRenderer, *DeviceResult, BadBouncesDesc );
    LUMEN_CHECK_HAS_ERROR( BadStart );
    LUMEN_CHECK_EQ( BadStart.Error().Code, ERendererError::InvalidDesc );

    FRenderer BadScaleRenderer;
    FRendererDesc BadScaleDesc{
        .SnapshotStream     = &Stream,
        .Extent             = { 32U, 32U, 1U },
        .NativeWindow       = {},
        .Backend            = ERendererBackend::Null,
        .CommandCapacity    = 64ULL,
        .Shaders            = {},
        .Technique          = ERenderTechnique::PathTracing,
        .Settings           = { .Image = { .RenderScale = 2.0F }, .PathTracing = { .TargetSamples = 0U } },
        .ProxyCapacity      = 16ULL,
        .AssetCapacity      = 8ULL,
        .Readback           = {},
        .Feature            = {},
        .PathTracingShaders = MakeNullPathTracingShaders(),
    };
    const auto BadScaleStart = StartWithTestDevice( BadScaleRenderer, *DeviceResult, BadScaleDesc );
    LUMEN_CHECK_HAS_ERROR( BadScaleStart );
    LUMEN_CHECK_EQ( BadScaleStart.Error().Code, ERendererError::InvalidDesc );

    FRenderer BadEnvRenderer;
    FRenderEnvironment InvalidEnv;
    InvalidEnv.Turbidity = 0.0F;
    const auto BadEnv    = BadEnvRenderer.RequestEnvironmentUpdate( InvalidEnv );
    LUMEN_CHECK_HAS_ERROR( BadEnv );
    LUMEN_CHECK_EQ( BadEnv.Error().Code, ERendererError::InvalidDesc );
}

LUMEN_INTEGRATION_TEST( FPathTracingPass_Null, SampleCountGrowsFadesOnChangesAndStabilizesAtTarget )
{
    RHI::Tests::IRHIConformanceDeviceFactory &Factory = RHI::Tests::GetRHIConformanceDeviceFactory();
    const auto DeviceResult                           = Factory.CreateDevice( true );
    LUMEN_CHECK_HAS_VALUE( DeviceResult );
    if ( not DeviceResult )
    {
        return;
    }

    FRenderSnapshotStream Stream(
        { .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 8ULL, .LightCapacity = 8ULL } );
    FSceneExtractor Extractor( Stream );
    LUMEN_CHECK_TRUE( PublishScene( Extractor, 1ULL, Maths::FVec3f{ 0.0F, 3.0F, 4.0F } ) );

    const auto Positions = MakeFloorPositions();
    const auto Normals   = MakeFloorNormals();
    const auto Indices   = MakeFloorIndices();

    FRenderer Renderer;
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterGeometry( { .Id        = FloorGeometryId,
                                                        .Positions = { Positions.data(), Positions.size() },
                                                        .Normals   = { Normals.data(), Normals.size() },
                                                        .Indices   = { Indices.data(), Indices.size() } } ) );
    LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial( {
        .Id      = FloorMaterialId,
        .Shaders = {},
        .Surface = TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.75F }, .Roughness = 0.9F } },
    } ) );

    FRenderEnvironment InitialEnv;
    InitialEnv.Generation = 1ULL;
    LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( InitialEnv ) );

    const FRendererDesc Desc{
        .SnapshotStream     = &Stream,
        .Extent             = { 32U, 32U, 1U },
        .NativeWindow       = {},
        .Backend            = ERendererBackend::Null,
        .CommandCapacity    = 64ULL,
        .Shaders            = {},
        .Technique          = ERenderTechnique::PathTracing,
        .Settings           = { .PathTracing = { .MaxBounces = 4U, .TargetSamples = 3U } },
        .ProxyCapacity      = 16ULL,
        .AssetCapacity      = 8ULL,
        .Readback           = { 32ULL * 32ULL * 4ULL },
        .Feature            = {},
        .PathTracingShaders = MakeNullPathTracingShaders(),
    };
    LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, *DeviceResult, Desc ) );

    UInt64 FrameIndex       = 0ULL;
    UInt64 ExpectedDraws    = 0ULL;
    const auto RenderFrames = [&Renderer, &FrameIndex, &ExpectedDraws] ( const UInt64 InCount, const UInt64 InDrawsPerFrame )
    {
        for ( UInt64 Frame = 0ULL; Frame < InCount; ++Frame )
        {
            RenderOneFrameAndWait( Renderer, ++FrameIndex );
        }
        Renderer.SwapStatusBuffers();
        ExpectedDraws += InCount * InDrawsPerFrame;
        LUMEN_CHECK_EQ( Renderer.GetStatus().DrawCallCount, ExpectedDraws );
    };

    /**
     * INFO: The first frame traces every pixel. The following ones trace one slot each: a sample takes SlotCount of them.
     */
    RenderFrames( 1ULL, FirstFrameDraws );
    LUMEN_CHECK_EQ( Renderer.GetStatus().ExtensionFrameCount, 1ULL );
    LUMEN_CHECK_FALSE( Renderer.GetStatus().bHasForwardPass );

    RenderFrames( PathTracing::SlotCount - 1ULL, SettledFrameDraws );
    LUMEN_CHECK_EQ( Renderer.GetStatus().ExtensionFrameCount, 1ULL );
    RenderFrames( 1ULL, SettledFrameDraws );
    LUMEN_CHECK_EQ( Renderer.GetStatus().ExtensionFrameCount, 2ULL );
    RenderFrames( PathTracing::SlotCount, SettledFrameDraws );
    LUMEN_CHECK_EQ( Renderer.GetStatus().ExtensionFrameCount, 3ULL );

    /**
     * INFO: Once TargetSamples is reached, tracing stops and ExtensionFrameCount stays frozen; the last image is only
     *       drawn again.
     */
    RenderFrames( 2ULL, IdleFrameDraws );
    LUMEN_CHECK_EQ( Renderer.GetStatus().ExtensionFrameCount, 3ULL );

    /**
     * INFO: Bumping environment generation keeps at most half the target of the old samples (one here), so
     *       tracing resumes on the next frame and the new lighting quickly outweighs the old. Every slot is
     *       reprojected once to forget the old light.
     */
    FRenderEnvironment UpdatedEnv = InitialEnv;
    UpdatedEnv.Generation         = 2ULL;
    LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( UpdatedEnv ) );
    RenderFrames( 1ULL, MovingFrameDraws );
    LUMEN_CHECK_EQ( Renderer.GetStatus().ExtensionFrameCount, 1ULL );
    RenderFrames( PathTracing::SlotCount - 1ULL, MovingFrameDraws );
    LUMEN_CHECK_EQ( Renderer.GetStatus().ExtensionFrameCount, 2ULL );

    /**
     * INFO: Moving the camera bounds the reprojected history the same way, without failing or dropping proxies.
     */
    LUMEN_CHECK_TRUE( PublishScene( Extractor, FrameIndex + 1ULL, Maths::FVec3f{ 1.0F, 3.0F, 4.0F } ) );
    RenderFrames( 1ULL, MovingFrameDraws );
    LUMEN_CHECK_EQ( Renderer.GetStatus().ExtensionFrameCount, 1ULL );
    LUMEN_CHECK_EQ( Renderer.GetStatus().ProxyCount, 1ULL );

    Renderer.RequestStop();
    Renderer.Join();
}

LUMEN_INTEGRATION_TEST( FTechniqueSwitch_Null, SwitchesBetweenRasterAndPathTracingWithoutRestartingTheSession )
{
    RHI::Tests::IRHIConformanceDeviceFactory &Factory = RHI::Tests::GetRHIConformanceDeviceFactory();
    const auto DeviceResult                           = Factory.CreateDevice( true );
    LUMEN_CHECK_HAS_VALUE( DeviceResult );
    if ( not DeviceResult )
    {
        return;
    }

    FSwitchFixture Fixture;
    LUMEN_CHECK_TRUE( Fixture.Start( *DeviceResult, ERenderTechnique::Raster,
                                     ERenderTechniqueMask::Raster | ERenderTechniqueMask::PathTracing,
                                     MakeNullPathTracingShaders() ) );

    /**
     * INFO: Raster first: one forward draw, no path tracing sample.
     */
    LUMEN_CHECK_EQ( Fixture.RenderFrame(), 1ULL );
    LUMEN_CHECK_EQ( Fixture.Renderer.GetStatus().Technique, ERenderTechnique::Raster );
    LUMEN_CHECK_TRUE( Fixture.Renderer.GetStatus().bHasForwardPass );
    LUMEN_CHECK_EQ( Fixture.Renderer.GetStatus().ExtensionFrameCount, 0ULL );

    /**
     * INFO: The switch lands before the next frame: that frame is already a traced one starting at one sample.
     */
    LUMEN_CHECK_HAS_VALUE( Fixture.Renderer.RequestTechnique( ERenderTechnique::PathTracing ) );
    LUMEN_CHECK_EQ( Fixture.RenderFrame(), FirstFrameDraws );
    LUMEN_CHECK_EQ( Fixture.Renderer.GetStatus().Technique, ERenderTechnique::PathTracing );
    LUMEN_CHECK_FALSE( Fixture.Renderer.GetStatus().bHasForwardPass );
    LUMEN_CHECK_EQ( Fixture.Renderer.GetStatus().ExtensionFrameCount, 1ULL );
    LUMEN_CHECK_EQ( Fixture.Renderer.GetStatus().ProxyCount, 1ULL );

    for ( UInt32 Slot = 0U; Slot < PathTracing::SlotCount; ++Slot )
    {
        LUMEN_CHECK_EQ( Fixture.RenderFrame(), SettledFrameDraws );
    }
    LUMEN_CHECK_EQ( Fixture.Renderer.GetStatus().ExtensionFrameCount, 2ULL );

    /**
     * INFO: Back to raster: the pass is gone, the forward pass draws again and the sample counter reads zero.
     */
    LUMEN_CHECK_HAS_VALUE( Fixture.Renderer.RequestTechnique( ERenderTechnique::Raster ) );
    LUMEN_CHECK_EQ( Fixture.RenderFrame(), 1ULL );
    LUMEN_CHECK_EQ( Fixture.Renderer.GetStatus().Technique, ERenderTechnique::Raster );
    LUMEN_CHECK_TRUE( Fixture.Renderer.GetStatus().bHasForwardPass );
    LUMEN_CHECK_EQ( Fixture.Renderer.GetStatus().ExtensionFrameCount, 0ULL );

    /**
     * INFO: Raster to raster changes nothing, a second path tracing switch starts a fresh accumulation, and asking for
     *       path tracing while it runs leaves that accumulation alone.
     */
    LUMEN_CHECK_HAS_VALUE( Fixture.Renderer.RequestTechnique( ERenderTechnique::Raster ) );
    LUMEN_CHECK_EQ( Fixture.RenderFrame(), 1ULL );
    LUMEN_CHECK_HAS_VALUE( Fixture.Renderer.RequestTechnique( ERenderTechnique::PathTracing ) );
    for ( UInt32 Frame = 0U; Frame <= PathTracing::SlotCount; ++Frame )
    {
        static_cast<void>( Fixture.RenderFrame() );
    }
    LUMEN_CHECK_EQ( Fixture.Renderer.GetStatus().ExtensionFrameCount, 2ULL );
    LUMEN_CHECK_HAS_VALUE( Fixture.Renderer.RequestTechnique( ERenderTechnique::PathTracing ) );
    LUMEN_CHECK_EQ( Fixture.RenderFrame(), SettledFrameDraws );
    LUMEN_CHECK_EQ( Fixture.Renderer.GetStatus().ExtensionFrameCount, 2ULL );
    LUMEN_CHECK_TRUE( Fixture.Renderer.DrainAssetFailures().empty() );

    Fixture.Renderer.RequestStop();
    Fixture.Renderer.Join();
}

LUMEN_INTEGRATION_TEST( FTechniqueSwitch_Null, StartsOnPathTracingAndSwitchesToRasterWithItsPreparedForwardPass )
{
    RHI::Tests::IRHIConformanceDeviceFactory &Factory = RHI::Tests::GetRHIConformanceDeviceFactory();
    const auto DeviceResult                           = Factory.CreateDevice( true );
    LUMEN_CHECK_HAS_VALUE( DeviceResult );
    if ( not DeviceResult )
    {
        return;
    }

    FSwitchFixture Fixture;
    LUMEN_CHECK_TRUE( Fixture.Start( *DeviceResult, ERenderTechnique::PathTracing,
                                     ERenderTechniqueMask::Raster | ERenderTechniqueMask::PathTracing,
                                     MakeNullPathTracingShaders() ) );

    LUMEN_CHECK_EQ( Fixture.RenderFrame(), FirstFrameDraws );
    LUMEN_CHECK_EQ( Fixture.Renderer.GetStatus().Technique, ERenderTechnique::PathTracing );
    LUMEN_CHECK_FALSE( Fixture.Renderer.GetStatus().bHasForwardPass );

    LUMEN_CHECK_HAS_VALUE( Fixture.Renderer.RequestTechnique( ERenderTechnique::Raster ) );
    LUMEN_CHECK_EQ( Fixture.RenderFrame(), 1ULL );
    LUMEN_CHECK_EQ( Fixture.Renderer.GetStatus().Technique, ERenderTechnique::Raster );
    LUMEN_CHECK_TRUE( Fixture.Renderer.GetStatus().bHasForwardPass );

    Fixture.Renderer.RequestStop();
    Fixture.Renderer.Join();
}

LUMEN_INTEGRATION_TEST( FTechniqueSwitch_Null, RejectsRequestsOutsideTheSessionContract )
{
    RHI::Tests::IRHIConformanceDeviceFactory &Factory = RHI::Tests::GetRHIConformanceDeviceFactory();
    const auto DeviceResult                           = Factory.CreateDevice( true );
    LUMEN_CHECK_HAS_VALUE( DeviceResult );
    if ( not DeviceResult )
    {
        return;
    }

    /**
     * INFO: Before Start there is no render thread to apply the change.
     */
    {
        FRenderer NotStarted;
        const auto Result = NotStarted.RequestTechnique( ERenderTechnique::Raster );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, ERendererError::NotRunning );
    }

    /**
     * INFO: The default allowed set is the starting technique alone: the session stays immutable as before.
     */
    {
        FSwitchFixture Fixture;
        LUMEN_CHECK_TRUE( Fixture.Start( *DeviceResult, ERenderTechnique::PathTracing, ERenderTechniqueMask::None,
                                         MakeNullPathTracingShaders() ) );
        const auto Raster = Fixture.Renderer.RequestTechnique( ERenderTechnique::Raster );
        LUMEN_CHECK_HAS_ERROR( Raster );
        LUMEN_CHECK_EQ( Raster.Error().Code, ERendererError::CapabilityUnsupported );
        LUMEN_CHECK_HAS_VALUE( Fixture.Renderer.RequestTechnique( ERenderTechnique::PathTracing ) );

        const auto Undefined = Fixture.Renderer.RequestTechnique( static_cast<ERenderTechnique>( 9U ) );
        LUMEN_CHECK_HAS_ERROR( Undefined );
        LUMEN_CHECK_EQ( Undefined.Error().Code, ERendererError::InvalidDesc );

        Fixture.Renderer.RequestStop();
        Fixture.Renderer.Join();
    }

    /**
     * INFO: A custom feature replaces the default path, so there is no technique to switch.
     */
    {
        FSwitchFixture Fixture;
        const TSharedPtr<IRenderFeature> Feature = MakeShared<FMinimalFrameExtension>();
        LUMEN_CHECK_TRUE( Fixture.Start( *DeviceResult, ERenderTechnique::Raster,
                                         ERenderTechniqueMask::Raster | ERenderTechniqueMask::PathTracing,
                                         MakeNullPathTracingShaders(), Feature ) );
        const auto Result = Fixture.Renderer.RequestTechnique( ERenderTechnique::PathTracing );
        LUMEN_CHECK_HAS_ERROR( Result );
        LUMEN_CHECK_EQ( Result.Error().Code, ERendererError::InvalidState );
        Fixture.Renderer.RequestStop();
        Fixture.Renderer.Join();
    }

    /**
     * INFO: Allowing path tracing is a Start-time promise: it needs its compiled shaders.
     */
    {
        FSwitchFixture Fixture;
        LUMEN_CHECK_FALSE( Fixture.Start( *DeviceResult, ERenderTechnique::Raster,
                                          ERenderTechniqueMask::Raster | ERenderTechniqueMask::PathTracing, {} ) );
    }
}

LUMEN_INTEGRATION_TEST( FRenderSettings_Null, ChangesTheRunningPassFromTheNextFrame )
{
    RHI::Tests::IRHIConformanceDeviceFactory &Factory = RHI::Tests::GetRHIConformanceDeviceFactory();
    const auto DeviceResult                           = Factory.CreateDevice( true );
    LUMEN_CHECK_HAS_VALUE( DeviceResult );
    if ( not DeviceResult )
    {
        return;
    }

    FSwitchFixture Fixture;
    LUMEN_CHECK_TRUE(
        Fixture.Start( *DeviceResult, ERenderTechnique::PathTracing, ERenderTechniqueMask::None, MakeNullPathTracingShaders() ) );
    FRenderSettings Settings = Fixture.Renderer.GetSettings();
    LUMEN_CHECK_EQ( Settings.PathTracing.MaxBounces, 4U );

    /** Requests the settings, renders one frame, and compares its draws and the samples of the image after it. */
    const auto CheckNextFrame = [&] ( const UInt64 InDraws, const UInt64 InSampleCount )
    {
        LUMEN_CHECK_HAS_VALUE( Fixture.Renderer.RequestSettings( Settings ) );
        LUMEN_CHECK_TRUE( Fixture.Renderer.GetSettings() == Settings );
        LUMEN_CHECK_EQ( Fixture.RenderFrame(), InDraws );
        LUMEN_CHECK_EQ( Fixture.Renderer.GetStatus().ExtensionFrameCount, InSampleCount );
    };

    CheckNextFrame( FirstFrameDraws, 1ULL );
    for ( UInt32 Slot = 1U; Slot < PathTracing::SlotCount; ++Slot )
    {
        CheckNextFrame( SettledFrameDraws, 1ULL );
    }

    /**
     * INFO: The exposure only changes how the image is shown; the denoiser how it is filtered.
     */
    Settings.Image.Exposure = 2.0F;
    CheckNextFrame( SettledFrameDraws, 2ULL );
    Settings.PathTracing.Denoise.PassCount = 2U;
    CheckNextFrame( SettledFrameDraws - 2ULL, 2ULL );
    Settings.PathTracing.bDenoise = false;
    CheckNextFrame( 1ULL + IdleFrameDraws, 2ULL );
    Settings.PathTracing.bDenoise          = true;
    Settings.PathTracing.Denoise.PassCount = 4U;
    CheckNextFrame( FullFrameDraws, 1ULL );

    /**
     * INFO: Every pixel each frame: a sample per frame, for the work of the four slots.
     */
    Settings.PathTracing.bInterleave = false;
    CheckNextFrame( PathTracing::SlotCount * ( SettledFrameDraws - IdleFrameDraws ) + IdleFrameDraws, 2ULL );
    CheckNextFrame( PathTracing::SlotCount * ( SettledFrameDraws - IdleFrameDraws ) + IdleFrameDraws, 3ULL );

    /**
     * INFO: Another integrator or another resolution is another image.
     */
    Settings.PathTracing.MaxBounces = 2U;
    CheckNextFrame( FullFrameDraws, 1ULL );
    Settings.Image.RenderScale = 0.5F;
    CheckNextFrame( FullFrameDraws, 1ULL );

    /**
     * INFO: A target already reached stops the tracing, a higher one resumes it.
     */
    Settings.PathTracing.TargetSamples = 1U;
    CheckNextFrame( IdleFrameDraws, 1ULL );
    Settings.PathTracing.TargetSamples = 2U;
    CheckNextFrame( PathTracing::SlotCount * ( SettledFrameDraws - IdleFrameDraws ) + IdleFrameDraws, 2ULL );
    CheckNextFrame( IdleFrameDraws, 2ULL );

    /**
     * INFO: A refused request leaves everything as it was.
     */
    const FRenderSettings Kept      = Settings;
    Settings.PathTracing.MaxBounces = 0U;
    const auto Refused              = Fixture.Renderer.RequestSettings( Settings );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_EQ( Refused.Error().Code, ERendererError::InvalidDesc );
    LUMEN_CHECK_TRUE( Fixture.Renderer.GetSettings() == Kept );
    LUMEN_CHECK_EQ( Fixture.RenderFrame(), IdleFrameDraws );
    LUMEN_CHECK_TRUE( Fixture.Renderer.DrainAssetFailures().empty() );

    Fixture.Renderer.RequestStop();
    Fixture.Renderer.Join();
    const auto Stopped = Fixture.Renderer.RequestSettings( Kept );
    LUMEN_CHECK_HAS_ERROR( Stopped );
    LUMEN_CHECK_EQ( Stopped.Error().Code, ERendererError::NotRunning );
}

LUMEN_INTEGRATION_TEST( FRenderSettings_Null, OutliveTechniqueSwitchesAndApplyToTheNextPass )
{
    RHI::Tests::IRHIConformanceDeviceFactory &Factory = RHI::Tests::GetRHIConformanceDeviceFactory();
    const auto DeviceResult                           = Factory.CreateDevice( true );
    LUMEN_CHECK_HAS_VALUE( DeviceResult );
    if ( not DeviceResult )
    {
        return;
    }

    FSwitchFixture Fixture;
    LUMEN_CHECK_TRUE( Fixture.Start( *DeviceResult, ERenderTechnique::Raster,
                                     ERenderTechniqueMask::Raster | ERenderTechniqueMask::PathTracing,
                                     MakeNullPathTracingShaders() ) );
    LUMEN_CHECK_EQ( Fixture.RenderFrame(), 1ULL );

    /**
     * INFO: Requested while the raster technique runs: the path tracing pass built later starts from them, each time.
     */
    FRenderSettings Settings               = Fixture.Renderer.GetSettings();
    Settings.PathTracing.Denoise.PassCount = 2U;
    LUMEN_CHECK_HAS_VALUE( Fixture.Renderer.RequestSettings( Settings ) );
    LUMEN_CHECK_EQ( Fixture.RenderFrame(), 1ULL );
    for ( UInt32 Round = 0U; Round < 2U; ++Round )
    {
        LUMEN_CHECK_HAS_VALUE( Fixture.Renderer.RequestTechnique( ERenderTechnique::PathTracing ) );
        LUMEN_CHECK_EQ( Fixture.RenderFrame(), FirstFrameDraws - PathTracing::SlotCount * 2ULL );
        LUMEN_CHECK_EQ( Fixture.RenderFrame(), SettledFrameDraws - 2ULL );
        LUMEN_CHECK_HAS_VALUE( Fixture.Renderer.RequestTechnique( ERenderTechnique::Raster ) );
        LUMEN_CHECK_EQ( Fixture.RenderFrame(), 1ULL );
    }
    LUMEN_CHECK_TRUE( Fixture.Renderer.GetSettings() == Settings );

    Fixture.Renderer.RequestStop();
    Fixture.Renderer.Join();
}

LUMEN_INTEGRATION_TEST( FRenderSettings_Null, AScaleTheDeviceCannotServeKeepsThePreviousSettingsAndReportsTheFailure )
{
    RHI::Tests::IRHIConformanceDeviceFactory &Factory = RHI::Tests::GetRHIConformanceDeviceFactory();
    const auto DeviceResult                           = Factory.CreateDevice( true );
    LUMEN_CHECK_HAS_VALUE( DeviceResult );
    if ( not DeviceResult )
    {
        return;
    }

    /**
     * INFO: The history is a texture twice as high as the image: at full scale it exceeds what the device accepts.
     */
    FSwitchFixture Fixture;
    Fixture.Extent                     = { 4U, ( *DeviceResult )->GetLimits().MaxTextureDimension2D / 2U + 8U, 1U };
    Fixture.Settings.Image.RenderScale = 0.5F;
    LUMEN_CHECK_TRUE(
        Fixture.Start( *DeviceResult, ERenderTechnique::PathTracing, ERenderTechniqueMask::None, MakeNullPathTracingShaders() ) );
    LUMEN_CHECK_EQ( Fixture.RenderFrame(), FirstFrameDraws );

    FRenderSettings TooLarge   = Fixture.Settings;
    TooLarge.Image.RenderScale = 1.0F;
    LUMEN_CHECK_HAS_VALUE( Fixture.Renderer.RequestSettings( TooLarge ) );
    LUMEN_CHECK_EQ( Fixture.RenderFrame(), SettledFrameDraws );
    LUMEN_CHECK_TRUE( Fixture.Renderer.GetSettings() == Fixture.Settings );

    const TVector<FRenderAssetFailure> Failures = Fixture.Renderer.DrainAssetFailures();
    LUMEN_CHECK_EQ( Failures.size(), 1ULL );
    if ( Failures.size() == 1ULL )
    {
        LUMEN_CHECK_EQ( Failures.front().Kind, ERenderAssetKind::Settings );
        LUMEN_CHECK_FALSE( Failures.front().Message.empty() );
    }

    Fixture.Renderer.RequestStop();
    Fixture.Renderer.Join();
}

LUMEN_INTEGRATION_TEST( FTechniqueSwitch_Null, FailedSwitchKeepsThePreviousTechniqueAndReportsTheFailure )
{
    RHI::Tests::IRHIConformanceDeviceFactory &Factory = RHI::Tests::GetRHIConformanceDeviceFactory();
    const auto DeviceResult                           = Factory.CreateDevice( true );
    LUMEN_CHECK_HAS_VALUE( DeviceResult );
    if ( not DeviceResult )
    {
        return;
    }

    /**
     * INFO: Non-empty bytecode passes the Start gate; the pass rejects the wrong inline block size when it is built.
     */
    FRenderPathTracingShaderSet BrokenShaders = MakeNullPathTracingShaders();
    BrokenShaders.InlineConstantBytes         = 4U;

    FSwitchFixture Fixture;
    LUMEN_CHECK_TRUE( Fixture.Start( *DeviceResult, ERenderTechnique::Raster,
                                     ERenderTechniqueMask::Raster | ERenderTechniqueMask::PathTracing, BrokenShaders ) );
    LUMEN_CHECK_EQ( Fixture.RenderFrame(), 1ULL );

    LUMEN_CHECK_HAS_VALUE( Fixture.Renderer.RequestTechnique( ERenderTechnique::PathTracing ) );
    LUMEN_CHECK_EQ( Fixture.RenderFrame(), 1ULL );
    LUMEN_CHECK_EQ( Fixture.Renderer.GetStatus().Technique, ERenderTechnique::Raster );
    LUMEN_CHECK_TRUE( Fixture.Renderer.GetStatus().bHasForwardPass );

    const TVector<FRenderAssetFailure> Failures = Fixture.Renderer.DrainAssetFailures();
    LUMEN_CHECK_EQ( Failures.size(), 1ULL );
    if ( Failures.size() == 1ULL )
    {
        LUMEN_CHECK_EQ( Failures.front().Kind, ERenderAssetKind::Technique );
        LUMEN_CHECK_EQ( Failures.front().Id, static_cast<UInt64>( ERenderTechnique::PathTracing ) );
        LUMEN_CHECK_FALSE( Failures.front().Message.empty() );
    }

    Fixture.Renderer.RequestStop();
    Fixture.Renderer.Join();
}

} // namespace Lumen

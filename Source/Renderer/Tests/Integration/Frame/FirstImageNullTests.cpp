/**
 * @file FirstImageNullTests.cpp
 * @brief Deterministic Null coverage of proxies, the first opaque image and presentation ordering.
 */

#include <Renderer/Backend/StartWithTestDevice.hpp>
#include <Renderer/Execution/Renderer.hpp>
#include <Renderer/Execution/RendererSession.hpp>

#include <Memory/SharedPtr.hpp>

#include <Renderer/Frame/RenderFrameContracts.hpp>

#include <HAL/PlatformTime.hpp>

#include <Device/NullDevice.hpp>
#include <Device/NullFaultPlan.hpp>
#include <Device/RHIConformanceDeviceFactory.hpp>
#include <Presentation/NullPresentation.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Presentation/IRHISwapchain.hpp>
#include <RHI/Queue/IRHIQueue.hpp>

#include <Rendering/RenderSnapshotStream.hpp>
#include <Rendering/SceneExtractor.hpp>

#include <Templates/Array.hpp>
#include <Tests/UnitTest.hpp>

#include <array>

namespace Lumen
{

namespace
{

    constexpr UInt64 FirstWorldId = 90001ULL;
    constexpr FRenderGeometryId QuadAsset{ 7ULL };
    constexpr FRenderProxyId QuadProxy{ 11ULL };
    constexpr FRenderProxyId CameraProxy{ 3ULL };

    [[nodiscard]] FRenderShaderSet MakeNullShaders () noexcept
    {
        return FRenderShaderSet{ .VertexBytecode   = { Byte{ 1U } },
                                 .PixelBytecode    = { Byte{ 1U } },
                                 .VertexEntryPoint = "main",
                                 .PixelEntryPoint  = "main",
                                 .Format           = ERenderShaderFormat::Null };
    }

    [[nodiscard]] std::array<Maths::FVec3f, 4U> MakeQuadVertices () noexcept
    {
        return {
            Maths::FVec3f{ -0.5F, -0.5F, 0.0F },
            Maths::FVec3f{ 0.5F, -0.5F, 0.0F },
            Maths::FVec3f{ 0.5F, 0.5F, 0.0F },
            Maths::FVec3f{ -0.5F, 0.5F, 0.0F },
        };
    }

    [[nodiscard]] TArray<Maths::FVec3f, 4U> MakeQuadColors () noexcept
    {
        return {
            Maths::FVec3f{ 1.0F, 0.0F, 0.0F },
            Maths::FVec3f{ 0.0F, 1.0F, 0.0F },
            Maths::FVec3f{ 0.0F, 0.0F, 1.0F },
            Maths::FVec3f{ 1.0F, 1.0F, 1.0F },
        };
    }

    [[nodiscard]] std::array<UInt32, 6U> MakeQuadIndices () noexcept
    {
        return { 0U, 1U, 2U, 0U, 2U, 3U };
    }

    [[nodiscard]] Bool PublishQuad ( FSceneExtractor &InExtractor, const Bool bIncludeMesh, const UInt64 InFrameIndex ) noexcept
    {
        const std::array<FRenderTransformRecord, 2U> Transforms = {
            FRenderTransformRecord{ .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
            FRenderTransformRecord{ .ProxyId = QuadProxy, .Flags = ERenderTransformFlags::Visible },
        };
        const FRenderMeshRecord Mesh{ .ProxyId        = QuadProxy,
                                      .GeometryId     = QuadAsset,
                                      .MaterialId     = FRenderMaterialId( 8ULL ),
                                      .TransformIndex = 1ULL,
                                      .Flags          = ERenderMeshFlags::Visible };
        const FRenderCameraRecord Camera{ .ProxyId = CameraProxy, .Flags = ERenderCameraFlags::Active };
        const std::array<FRenderMeshRecord, 1U> MeshStorage = { Mesh };
        const TSpan<const FRenderMeshRecord> Meshes =
            bIncludeMesh ? TSpan<const FRenderMeshRecord>( MeshStorage ) : TSpan<const FRenderMeshRecord>{};
        return InExtractor
            .Publish( { .WorldId    = FirstWorldId,
                        .FrameIndex = InFrameIndex,
                        .Transforms = Transforms,
                        .Meshes     = Meshes,
                        .Cameras    = TSpan<const FRenderCameraRecord>( &Camera, 1U ) } )
            .HasValue();
    }

    void RequestFrame ( FRenderer &InRenderer, const UInt64 InFrameIndex )
    {
        const Float64 Deadline = HAL::FPlatformTime::Seconds() + 2.0;
        while ( HAL::FPlatformTime::Seconds() < Deadline )
        {
            if ( InRenderer.RequestRender( InFrameIndex ).HasValue() )
            {
                return;
            }
            InRenderer.SwapStatusBuffers();
            HAL::FPlatformTime::Sleep( 0.001 );
        }
        LUMEN_CHECK_MSG( false, "Render request was never accepted" );
    }

    void WaitForFrame ( FRenderer &InRenderer, const UInt64 InFrameIndex )
    {
        const Float64 Deadline = HAL::FPlatformTime::Seconds() + 2.0;
        while ( HAL::FPlatformTime::Seconds() < Deadline )
        {
            InRenderer.SwapStatusBuffers();
            const FRenderFrameStatus &Status = InRenderer.GetStatus();
            if ( ( Status.LastConsumedFrame >= InFrameIndex and Status.LastSubmittedTimeline > 0ULL ) or
                 Status.Result == ERenderFrameResult::RHIError or Status.Result == ERenderFrameResult::GraphError or
                 Status.Result == ERenderFrameResult::CapacityExceeded or Status.Result == ERenderFrameResult::DeviceLost )
            {
                return;
            }
            HAL::FPlatformTime::Sleep( 0.001 );
        }
        LUMEN_CHECK_MSG( false, "Frame was never submitted" );
    }

    [[nodiscard]] Bool StartForwardRenderer ( FRenderer &InRenderer,
                                              const TSharedRef<RHI::IRHIDevice> &InDevice,
                                              FRenderSnapshotStream &InStream,
                                              const TSharedPtr<RHI::IRHISwapchain> &InSwapchain = {} )
    {
        const auto Vertices                    = MakeQuadVertices();
        const TArray<Maths::FVec3f, 4U> Colors = MakeQuadColors();
        const auto Indices                     = MakeQuadIndices();
        LUMEN_CHECK_HAS_VALUE(
            InRenderer.RegisterGeometry( { .Id = QuadAsset, .Positions = Vertices, .Colors = Colors, .Indices = Indices } ) );
        const FRendererDesc Desc{
            .SnapshotStream  = &InStream,
            .Extent          = { 64U, 64U, 1U },
            .NativeWindow    = {},
            .Backend         = ERendererBackend::Null,
            .CommandCapacity = 64ULL,
            .Shaders         = MakeNullShaders(),
            .ProxyCapacity   = 32ULL,
            .AssetCapacity   = 8ULL,
            .Readback        = InSwapchain ? FRenderFrameReadbackDesc{} : FRenderFrameReadbackDesc{ 64ULL * 64ULL * 4ULL },
            .Feature         = {},
        };
        LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( InRenderer, InDevice, Desc, InSwapchain ) );
        return InRenderer.IsRunning();
    }

    LUMEN_INTEGRATION_TEST( FFirstImage_Null, DrawsIndexedQuadAndExposesReadback )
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
        LUMEN_CHECK_TRUE( PublishQuad( Extractor, true, 1ULL ) );

        FRenderer Renderer;
        if ( not StartForwardRenderer( Renderer, *DeviceResult, Stream ) )
        {
            return;
        }

        RequestFrame( Renderer, 1ULL );
        WaitForFrame( Renderer, 1ULL );
        Renderer.SwapStatusBuffers();

        const FRenderFrameStatus &Status = Renderer.GetStatus();
        LUMEN_CHECK_TRUE( Status.LastSubmittedTimeline >= 1ULL );
        LUMEN_CHECK_EQ( Status.DrawCallCount, 1ULL );
        LUMEN_CHECK_EQ( Status.ProxyCount, 1ULL );
        LUMEN_CHECK_EQ( Status.Result, ERenderFrameResult::ReadbackReady );
        const auto Readback = Renderer.GetReadbackData();
        LUMEN_CHECK_TRUE( Readback.HasValue() );
        if ( Readback )
        {
            LUMEN_CHECK_EQ( Readback->size(), 64ULL * 64ULL * 4ULL );
        }
        LUMEN_CHECK_EQ( Status.ReadbackByteCount, 64ULL * 64ULL * 4ULL );
        Renderer.RequestStop();
        Renderer.Join();
    }

    LUMEN_INTEGRATION_TEST( FFirstImage_Null, MoreSamplesThanTheDeviceHasAreRefusedNamingItsMaximum )
    {
        /**
         * INFO: The Null device rasterizes at most eight samples per pixel.
         */
        const TSharedRef<RHI::IRHIDevice> Device = MakeShared<RHI::Tests::FNullDevice>( RHI::Tests::FNullDeviceDesc{} );
        FRenderSnapshotStream Stream(
            { .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 8ULL, .LightCapacity = 8ULL } );

        FRendererDesc Desc{
            .SnapshotStream  = &Stream,
            .Extent          = { 64U, 64U, 1U },
            .NativeWindow    = {},
            .Backend         = ERendererBackend::Null,
            .CommandCapacity = 64ULL,
            .Shaders         = MakeNullShaders(),
            .ProxyCapacity   = 32ULL,
            .AssetCapacity   = 8ULL,
            .Readback        = {},
            .Feature         = {},
        };
        Desc.Settings.AntiAliasing.Samples = 16U;

        FRenderer Refused;
        const TExpected<void, FRendererError> Started = StartWithTestDevice( Refused, Device, Desc, {} );
        LUMEN_CHECK_HAS_ERROR( Started );
        if ( not Started )
        {
            LUMEN_CHECK_EQ( Started.Error().Code, ERendererError::CapabilityUnsupported );
            LUMEN_CHECK_TRUE( Started.Error().Message.contains( "at most 8" ) );
        }

        /**
         * INFO: The same request is accepted while another method is selected: only MSAA rasterizes the samples.
         */
        Desc.Settings.AntiAliasing.Method = EAntiAliasingMethod::FXAA;
        FRenderer Renderer;
        LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, Device, Desc, {} ) );

        FRenderSettings Settings                        = Desc.Settings;
        Settings.AntiAliasing.Method                    = EAntiAliasingMethod::MSAA;
        const TExpected<void, FRendererError> Requested = Renderer.RequestSettings( Settings );
        LUMEN_CHECK_HAS_ERROR( Requested );
        if ( not Requested )
        {
            LUMEN_CHECK_EQ( Requested.Error().Code, ERendererError::CapabilityUnsupported );
        }
        LUMEN_CHECK_TRUE( Renderer.GetSettings() == Desc.Settings );
        Renderer.RequestStop();
        Renderer.Join();
    }

    LUMEN_INTEGRATION_TEST( FFirstImage_Null, MeasuresFramesWithAndWithoutTimestamps )
    {
        for ( const Bool bHasTimestamps : { true, false } )
        {
            RHI::Tests::FNullDeviceDesc DeviceDesc;
            if ( not bHasTimestamps )
            {
                DeviceDesc.Adapter.Capabilities.Features =
                    RHI::ERHICapabilityFlags::DynamicRendering | RHI::ERHICapabilityFlags::TimelineSemaphores;
            }
            const TSharedRef<RHI::IRHIDevice> Device = MakeShared<RHI::Tests::FNullDevice>( DeviceDesc );

            FRenderSnapshotStream Stream(
                { .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 8ULL, .LightCapacity = 8ULL } );
            FSceneExtractor Extractor( Stream );
            LUMEN_CHECK_TRUE( PublishQuad( Extractor, true, 1ULL ) );
            FRenderer Renderer;
            LUMEN_CHECK_TRUE( StartForwardRenderer( Renderer, Device, Stream ) );

            /** The time of a frame is read at the latest when the next one starts. */
            for ( const UInt64 FrameIndex : { 1ULL, 2ULL } )
            {
                RequestFrame( Renderer, FrameIndex );
                WaitForFrame( Renderer, FrameIndex );
            }
            Renderer.SwapStatusBuffers();
            const FRenderFrameStatus &Status = Renderer.GetStatus();
            LUMEN_CHECK_EQ( Status.Result, ERenderFrameResult::ReadbackReady );
            LUMEN_CHECK_EQ( Status.RenderedFrameCount, 2ULL );
            LUMEN_CHECK_TRUE( Status.RenderBusyNanoseconds > 0ULL );
            LUMEN_CHECK_EQ( Status.GpuTimedFrameCount > 0ULL, bHasTimestamps );
            LUMEN_CHECK_EQ( Status.GpuBusyNanoseconds, Status.GpuTimedFrameCount );
            LUMEN_CHECK_TRUE( Status.VideoMemoryBytes >= 64ULL * 64ULL * 4ULL );
            LUMEN_CHECK_EQ( Status.VideoMemoryTotalBytes, 0ULL );
            Renderer.RequestStop();
            Renderer.Join();
        }
    }

    LUMEN_INTEGRATION_TEST( FFirstImage_Null, PresentsAcquiredImageInAcquireSubmitOrder )
    {
        RHI::Tests::IRHIConformanceDeviceFactory &Factory = RHI::Tests::GetRHIConformanceDeviceFactory();
        const auto DeviceResult                           = Factory.CreateDevice( false );
        LUMEN_CHECK_HAS_VALUE( DeviceResult );
        if ( not DeviceResult )
        {
            return;
        }
        const auto SwapchainResult = Factory.CreateSwapchain( **DeviceResult );
        LUMEN_CHECK_HAS_VALUE( SwapchainResult );
        if ( not SwapchainResult )
        {
            return;
        }

        FRenderSnapshotStream Stream(
            { .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 8ULL, .LightCapacity = 8ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_TRUE( PublishQuad( Extractor, true, 1ULL ) );

        FRenderer Renderer;
        if ( not StartForwardRenderer( Renderer, *DeviceResult, Stream, *SwapchainResult ) )
        {
            return;
        }

        RequestFrame( Renderer, 1ULL );
        WaitForFrame( Renderer, 1ULL );
        Renderer.SwapStatusBuffers();
        LUMEN_CHECK_EQ( Renderer.GetStatus().PresentCount, 1ULL );
        LUMEN_CHECK_EQ( Renderer.GetStatus().Result, ERenderFrameResult::Presented );
        LUMEN_CHECK_EQ( Renderer.GetStatus().LastPresentIntervalNanoseconds, 0ULL );

        RequestFrame( Renderer, 2ULL );
        WaitForFrame( Renderer, 2ULL );
        Renderer.SwapStatusBuffers();
        LUMEN_CHECK_EQ( Renderer.GetStatus().PresentCount, 2ULL );
        LUMEN_CHECK_TRUE( Renderer.GetStatus().LastPresentIntervalNanoseconds > 0ULL );
        LUMEN_CHECK_EQ( Renderer.GetStatus().PreviousPresentIntervalNanoseconds, 0ULL );

        Renderer.RequestStop();
        Renderer.Join();
    }

    LUMEN_INTEGRATION_TEST( FFirstImage_Null, RemovesRetiredProxyAfterSkippedFrames )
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
        LUMEN_CHECK_TRUE( PublishQuad( Extractor, true, 1ULL ) );
        LUMEN_CHECK_TRUE( PublishQuad( Extractor, false, 2ULL ) );
        LUMEN_CHECK_TRUE( PublishQuad( Extractor, false, 3ULL ) );

        FRenderer Renderer;
        if ( not StartForwardRenderer( Renderer, *DeviceResult, Stream ) )
        {
            return;
        }

        RequestFrame( Renderer, 3ULL );
        WaitForFrame( Renderer, 3ULL );
        Renderer.RequestStop();
        Renderer.Join();
        Renderer.SwapStatusBuffers();

        const FRenderFrameStatus &Status = Renderer.GetStatus();
        LUMEN_CHECK_EQ( Status.LastConsumedSequence, 3ULL );
        LUMEN_CHECK_EQ( Status.ProxyCount, 0ULL );
        LUMEN_CHECK_EQ( Status.DrawCallCount, 0ULL );
        LUMEN_CHECK_TRUE( Status.DroppedSnapshotCount >= 1ULL );
    }

    LUMEN_INTEGRATION_TEST( FFirstImage_Null, ValidationAcceptsGraphBarriersAndIndexedDraw )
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
        LUMEN_CHECK_TRUE( PublishQuad( Extractor, true, 1ULL ) );

        FRenderer Renderer;
        if ( not StartForwardRenderer( Renderer, *DeviceResult, Stream ) )
        {
            return;
        }
        RequestFrame( Renderer, 1ULL );
        WaitForFrame( Renderer, 1ULL );
        Renderer.RequestStop();
        Renderer.Join();
        Renderer.SwapStatusBuffers();

        LUMEN_CHECK_EQ( Renderer.GetStatus().DrawCallCount, 1ULL );
        LUMEN_CHECK_NOT_EQ( Renderer.GetStatus().Result, ERenderFrameResult::RHIError );
        LUMEN_CHECK_NOT_EQ( Renderer.GetStatus().Result, ERenderFrameResult::InvalidState );
    }

    LUMEN_INTEGRATION_TEST( FFirstImage_Null, DeviceLossStopsPresentation )
    {
        RHI::Tests::IRHIConformanceDeviceFactory &Factory = RHI::Tests::GetRHIConformanceDeviceFactory();
        const auto DeviceResult                           = Factory.CreateDevice( false );
        LUMEN_CHECK_HAS_VALUE( DeviceResult );
        if ( not DeviceResult )
        {
            return;
        }
        const auto SwapchainResult = Factory.CreateSwapchain( **DeviceResult );
        LUMEN_CHECK_HAS_VALUE( SwapchainResult );
        if ( not SwapchainResult )
        {
            return;
        }

        FRenderSnapshotStream Stream(
            { .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 8ULL, .LightCapacity = 8ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_TRUE( PublishQuad( Extractor, true, 1ULL ) );

        FRenderer Renderer;
        if ( not StartForwardRenderer( Renderer, *DeviceResult, Stream, *SwapchainResult ) )
        {
            return;
        }
        LUMEN_CHECK_TRUE( Factory.InjectDeviceLost( **DeviceResult ) );

        RequestFrame( Renderer, 1ULL );
        WaitForFrame( Renderer, 1ULL );
        Renderer.SwapStatusBuffers();
        LUMEN_CHECK_EQ( Renderer.GetStatus().Result, ERenderFrameResult::DeviceLost );
        LUMEN_CHECK_EQ( Renderer.GetStatus().PresentCount, 0ULL );
        Renderer.RequestStop();
        Renderer.Join();
    }

    LUMEN_INTEGRATION_TEST( FFirstImage_Null, MaterialsBootstrapForwardBeforeAndAfterStart )
    {
        const auto CheckBootstrap = [] ( const Bool bDynamic )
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
            LUMEN_CHECK_TRUE( PublishQuad( Extractor, true, 1ULL ) );

            FRenderer Renderer;
            const auto Vertices                    = MakeQuadVertices();
            const TArray<Maths::FVec3f, 4U> Colors = MakeQuadColors();
            const auto Indices                     = MakeQuadIndices();
            LUMEN_CHECK_HAS_VALUE(
                Renderer.RegisterGeometry( { .Id = QuadAsset, .Positions = Vertices, .Colors = Colors, .Indices = Indices } ) );

            const TSharedPtr<const FRenderShaderSet> Shaders = MakeShared<const FRenderShaderSet>( MakeNullShaders() );
            const FRenderMaterialAssetDesc Material{
                .Id = FRenderMaterialId{ 8ULL }, .Shaders = Shaders, .Cull = ERenderCullMode::None };
            if ( not bDynamic )
            {
                LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial( Material ) );
            }

            const FRendererDesc Desc{
                .SnapshotStream  = &Stream,
                .Extent          = { 64U, 64U, 1U },
                .NativeWindow    = {},
                .Backend         = ERendererBackend::Null,
                .CommandCapacity = 64ULL,
                .Shaders         = {},
                .ProxyCapacity   = 32ULL,
                .AssetCapacity   = 8ULL,
                .Readback        = {},
                .Feature         = {},
            };
            LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, *DeviceResult, Desc ) );
            if ( bDynamic )
            {
                LUMEN_CHECK_HAS_VALUE( Renderer.RequestCreateMaterial( Material ) );
            }

            RequestFrame( Renderer, 1ULL );
            WaitForFrame( Renderer, 1ULL );
            Renderer.SwapStatusBuffers();
            const FRenderFrameStatus &Status = Renderer.GetStatus();
            LUMEN_CHECK_EQ( Status.DrawCallCount, 1ULL );
            LUMEN_CHECK_EQ( Status.ProxyCount, 1ULL );
            LUMEN_CHECK_EQ( Status.SnapshotMeshCount, 1ULL );
            LUMEN_CHECK_EQ( Status.RejectedProxyCount, 0ULL );
            LUMEN_CHECK_TRUE( Status.bHasActiveCamera );
            LUMEN_CHECK_TRUE( Status.bHasForwardPass );
            LUMEN_CHECK_FALSE( Status.bHasCustomFeature );
            Renderer.RequestStop();
            Renderer.Join();
        };

        CheckBootstrap( false );
        CheckBootstrap( true );
    }

    LUMEN_INTEGRATION_TEST( FFirstImage_Null, UndersizedInlineConstantsRejectStart )
    {
        /** A block too small for View, Projection and World is rejected before the renderer starts. */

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
        LUMEN_CHECK_TRUE( PublishQuad( Extractor, true, 1ULL ) );

        FRenderer Renderer;
        const auto Vertices                    = MakeQuadVertices();
        const TArray<Maths::FVec3f, 4U> Colors = MakeQuadColors();
        const auto Indices                     = MakeQuadIndices();
        LUMEN_CHECK_HAS_VALUE(
            Renderer.RegisterGeometry( { .Id = QuadAsset, .Positions = Vertices, .Colors = Colors, .Indices = Indices } ) );

        FRenderShaderSet UndersizedShaders    = MakeNullShaders();
        UndersizedShaders.InlineConstantBytes = 128U;

        const FRendererDesc Desc{
            .SnapshotStream  = &Stream,
            .Extent          = { 64U, 64U, 1U },
            .NativeWindow    = {},
            .Backend         = ERendererBackend::Null,
            .CommandCapacity = 64ULL,
            .Shaders         = UndersizedShaders,
            .ProxyCapacity   = 32ULL,
            .AssetCapacity   = 8ULL,
            .Readback        = {},
            .Feature         = {},
        };
        /**
         * INFO: A failed check throws, and ~FRenderer stops/joins on unwinding, so no cleanup branch is needed here.
         */
        const auto Started = StartWithTestDevice( Renderer, *DeviceResult, Desc );
        LUMEN_CHECK_HAS_ERROR( Started );
        LUMEN_CHECK_EQ( Started.Error().Code, ERendererError::InvalidDesc );
        LUMEN_CHECK_TRUE( Started.Error().Message.find( "192" ) != FString::npos );
    }

    LUMEN_INTEGRATION_TEST( FFirstImage_Null, PipelineCacheSharesByShaderAndCullAndEvictsOnRelease )
    {
        /**
         * INFO: Three materials over one shared shader set: two share the (set, None) pipeline
         *       key, one differs by culling. With the pinned session default the cache holds
         *       three entries after the first frame; releasing both None materials evicts
         *       their shared entry (proxies fall back to the default), and releasing the last
         *       material leaves only the pinned default: churn cannot grow the cache.
         */

        RHI::Tests::IRHIConformanceDeviceFactory &Factory = RHI::Tests::GetRHIConformanceDeviceFactory();
        const auto DeviceResult                           = Factory.CreateDevice( true );
        LUMEN_CHECK_HAS_VALUE( DeviceResult );
        if ( not DeviceResult )
        {
            return;
        }

        constexpr FRenderProxyId SecondProxy{ 12ULL };
        constexpr FRenderProxyId ThirdProxy{ 13ULL };
        constexpr FRenderMaterialId MaterialNoneFirst{ 10ULL };
        constexpr FRenderMaterialId MaterialNoneSecond{ 11ULL };
        constexpr FRenderMaterialId MaterialBack{ 12ULL };

        const auto PublishThreeProxies = [&] ( FSceneExtractor &InExtractor, const UInt64 InFrameIndex ) noexcept
        {
            const std::array<FRenderTransformRecord, 4U> Transforms = {
                FRenderTransformRecord{ .ProxyId = CameraProxy, .Flags = ERenderTransformFlags::Visible },
                FRenderTransformRecord{ .ProxyId = QuadProxy, .Flags = ERenderTransformFlags::Visible },
                FRenderTransformRecord{ .ProxyId = SecondProxy, .Flags = ERenderTransformFlags::Visible },
                FRenderTransformRecord{ .ProxyId = ThirdProxy, .Flags = ERenderTransformFlags::Visible },
            };
            const std::array<FRenderMeshRecord, 3U> Meshes = {
                FRenderMeshRecord{ .ProxyId        = QuadProxy,
                                   .GeometryId     = QuadAsset,
                                   .MaterialId     = MaterialNoneFirst,
                                   .TransformIndex = 1ULL,
                                   .Flags          = ERenderMeshFlags::Visible },
                FRenderMeshRecord{ .ProxyId        = SecondProxy,
                                   .GeometryId     = QuadAsset,
                                   .MaterialId     = MaterialNoneSecond,
                                   .TransformIndex = 2ULL,
                                   .Flags          = ERenderMeshFlags::Visible },
                FRenderMeshRecord{ .ProxyId        = ThirdProxy,
                                   .GeometryId     = QuadAsset,
                                   .MaterialId     = MaterialBack,
                                   .TransformIndex = 3ULL,
                                   .Flags          = ERenderMeshFlags::Visible },
            };
            const FRenderCameraRecord Camera{ .ProxyId = CameraProxy, .Flags = ERenderCameraFlags::Active };
            return InExtractor
                .Publish( { .WorldId    = FirstWorldId,
                            .FrameIndex = InFrameIndex,
                            .Transforms = TSpan<const FRenderTransformRecord>( Transforms.data(), Transforms.size() ),
                            .Meshes     = TSpan<const FRenderMeshRecord>( Meshes.data(), Meshes.size() ),
                            .Cameras    = TSpan<const FRenderCameraRecord>( &Camera, 1U ) } )
                .HasValue();
        };

        FRenderSnapshotStream Stream(
            { .TransformCapacity = 8ULL, .MeshCapacity = 8ULL, .CameraCapacity = 8ULL, .LightCapacity = 8ULL } );
        FSceneExtractor Extractor( Stream );
        LUMEN_CHECK_TRUE( PublishThreeProxies( Extractor, 1ULL ) );

        const TSharedPtr<const FRenderShaderSet> SharedSet = MakeShared<const FRenderShaderSet>( MakeNullShaders() );

        FRenderer Renderer;
        const auto Vertices                    = MakeQuadVertices();
        const TArray<Maths::FVec3f, 4U> Colors = MakeQuadColors();
        const auto Indices                     = MakeQuadIndices();
        LUMEN_CHECK_HAS_VALUE(
            Renderer.RegisterGeometry( { .Id = QuadAsset, .Positions = Vertices, .Colors = Colors, .Indices = Indices } ) );
        LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
            FRenderMaterialAssetDesc{ .Id = MaterialNoneFirst, .Shaders = SharedSet, .Cull = ERenderCullMode::None } ) );
        LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
            FRenderMaterialAssetDesc{ .Id = MaterialNoneSecond, .Shaders = SharedSet, .Cull = ERenderCullMode::None } ) );
        LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial(
            FRenderMaterialAssetDesc{ .Id = MaterialBack, .Shaders = SharedSet, .Cull = ERenderCullMode::Back } ) );

        const FRendererDesc Desc{
            .SnapshotStream  = &Stream,
            .Extent          = { 64U, 64U, 1U },
            .NativeWindow    = {},
            .Backend         = ERendererBackend::Null,
            .CommandCapacity = 64ULL,
            .Shaders         = MakeNullShaders(),
            .ProxyCapacity   = 32ULL,
            .AssetCapacity   = 8ULL,
            .Readback        = {},
            .Feature         = {},
        };
        LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, *DeviceResult, Desc ) );

        RequestFrame( Renderer, 1ULL );
        WaitForFrame( Renderer, 1ULL );
        Renderer.SwapStatusBuffers();
        LUMEN_CHECK_EQ( Renderer.GetStatus().DrawCallCount, 3ULL );
        LUMEN_CHECK_EQ( FRendererInternalAccess::GetPipelineCacheSize( Renderer ), 3ULL );

        LUMEN_CHECK_HAS_VALUE( Renderer.RequestReleaseMaterial( MaterialNoneFirst ) );
        LUMEN_CHECK_HAS_VALUE( Renderer.RequestReleaseMaterial( MaterialNoneSecond ) );
        LUMEN_CHECK_TRUE( PublishThreeProxies( Extractor, 2ULL ) );
        RequestFrame( Renderer, 2ULL );
        WaitForFrame( Renderer, 2ULL );
        Renderer.SwapStatusBuffers();
        LUMEN_CHECK_EQ( FRendererInternalAccess::GetPipelineCacheSize( Renderer ), 2ULL );

        LUMEN_CHECK_HAS_VALUE( Renderer.RequestReleaseMaterial( MaterialBack ) );
        LUMEN_CHECK_TRUE( PublishThreeProxies( Extractor, 3ULL ) );
        RequestFrame( Renderer, 3ULL );
        WaitForFrame( Renderer, 3ULL );
        Renderer.SwapStatusBuffers();
        LUMEN_CHECK_EQ( FRendererInternalAccess::GetPipelineCacheSize( Renderer ), 1ULL );
        LUMEN_CHECK_TRUE( Renderer.DrainAssetFailures().empty() );

        Renderer.RequestStop();
        Renderer.Join();
    }

    LUMEN_INTEGRATION_TEST( FFirstImage_Null, SurfaceMaterialUsesDefaultPipelineWithoutCrashing )
    {
        /**
         * INFO: A surface material has no shader set. Raster must bind the pinned session-default
         *       pipeline instead of dereferencing the null set, without creating a new entry.
         */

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
        LUMEN_CHECK_TRUE( PublishQuad( Extractor, true, 1ULL ) );

        FRenderer Renderer;
        const auto Vertices                    = MakeQuadVertices();
        const TArray<Maths::FVec3f, 4U> Colors = MakeQuadColors();
        const auto Indices                     = MakeQuadIndices();
        LUMEN_CHECK_HAS_VALUE(
            Renderer.RegisterGeometry( { .Id = QuadAsset, .Positions = Vertices, .Colors = Colors, .Indices = Indices } ) );
        LUMEN_CHECK_HAS_VALUE( Renderer.RegisterMaterial( FRenderMaterialAssetDesc{
            .Id      = FRenderMaterialId( 8ULL ),
            .Shaders = {},
            .Surface =
                TOptional<FSurfaceDesc>{ FSurfaceDesc{ .BaseColor = Maths::FVec3f{ 0.9F, 0.5F, 0.2F }, .Roughness = 0.25F } },
            .Cull = ERenderCullMode::Front,
        } ) );

        const FRendererDesc Desc{
            .SnapshotStream  = &Stream,
            .Extent          = { 64U, 64U, 1U },
            .NativeWindow    = {},
            .Backend         = ERendererBackend::Null,
            .CommandCapacity = 64ULL,
            .Shaders         = MakeNullShaders(),
            .ProxyCapacity   = 32ULL,
            .AssetCapacity   = 8ULL,
            .Readback        = FRenderFrameReadbackDesc{ 64ULL * 64ULL * 4ULL },
            .Feature         = {},
        };
        LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, *DeviceResult, Desc ) );

        RequestFrame( Renderer, 1ULL );
        WaitForFrame( Renderer, 1ULL );
        Renderer.SwapStatusBuffers();

        LUMEN_CHECK_EQ( Renderer.GetStatus().DrawCallCount, 1ULL );
        LUMEN_CHECK( Renderer.GetStatus().Result != ERenderFrameResult::RHIError );
        LUMEN_CHECK( Renderer.GetStatus().Result != ERenderFrameResult::GraphError );
        LUMEN_CHECK_EQ( FRendererInternalAccess::GetPipelineCacheSize( Renderer ), 1ULL );
        LUMEN_CHECK_TRUE( Renderer.DrainAssetFailures().empty() );

        Renderer.RequestStop();
        Renderer.Join();
    }

    LUMEN_INTEGRATION_TEST( FFirstImage_Null, EnvironmentUpdateCrossesStartBoundary )
    {
        FRenderer Renderer;
        FRenderEnvironment Invalid;
        Invalid.CloudCoverage = 2.0F;
        LUMEN_CHECK_HAS_ERROR( Renderer.RequestEnvironmentUpdate( Invalid ) );
        LUMEN_CHECK_EQ( Renderer.RequestEnvironmentUpdate( Invalid ).Error().Code, ERendererError::InvalidDesc );

        FRenderEnvironment Authored;
        Authored.Generation = 7ULL;
        LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( Authored ) );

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
        LUMEN_CHECK_TRUE( PublishQuad( Extractor, true, 1ULL ) );
        if ( not StartForwardRenderer( Renderer, *DeviceResult, Stream ) )
        {
            return;
        }

        LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( Authored ) );
        LUMEN_CHECK_HAS_ERROR( Renderer.RequestEnvironmentUpdate( Invalid ) );

        RequestFrame( Renderer, 1ULL );
        WaitForFrame( Renderer, 1ULL );
        Renderer.SwapStatusBuffers();
        LUMEN_CHECK_TRUE( Renderer.DrainAssetFailures().empty() );

        Renderer.RequestStop();
        Renderer.Join();
        const TExpected<void, FRendererError> AfterStop = Renderer.RequestEnvironmentUpdate( Authored );
        LUMEN_CHECK_HAS_ERROR( AfterStop );
        LUMEN_CHECK_EQ( AfterStop.Error().Code, ERendererError::InvalidState );
    }

} // namespace

} // namespace Lumen

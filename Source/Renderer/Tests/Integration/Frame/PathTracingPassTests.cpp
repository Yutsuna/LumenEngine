/**
 * @file PathTracingPassTests.cpp
 * @brief Deterministic Null-backend coverage of the path tracing pass, sample counts and validation gates.
 */

#include <Renderer/Backend/StartWithTestDevice.hpp>
#include <Renderer/Execution/Renderer.hpp>
#include <Renderer/Execution/RendererSession.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>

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
        Shaders.VertexBytecode          = { Byte{ 1U } };
        Shaders.AccumulatePixelBytecode = { Byte{ 1U } };
        Shaders.ResolvePixelBytecode    = { Byte{ 1U } };
        Shaders.Format                  = ERenderShaderFormat::Null;
        Shaders.InlineConstantBytes     = FRenderPathTracingShaderSet::ExpectedInlineConstantBytes;
        for ( UInt32 Slot = 0U; Slot < FRenderPathTracingShaderSet::ExpectedSceneBufferCount; ++Slot )
        {
            Shaders.SceneBufferSlots.push_back( Slot );
        }
        return Shaders;
    }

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

} // namespace

LUMEN_INTEGRATION_TEST( FPathTracingPass_Null, RejectsInvalidBudgetAndEnvironmentBeforeAndAfterStart )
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
        .SnapshotStream  = &Stream,
        .Extent          = { 32U, 32U, 1U },
        .NativeWindow    = {},
        .Backend         = ERendererBackend::Null,
        .CommandCapacity = 64ULL,
        .Shaders         = {},
        .Technique       = ERenderTechnique::PathTracing,
        .PathTracing     = { .MaxBounces = 0U, .TargetSamples = 0U, .RenderScale = 1.0F, .Exposure = 1.0F, .bAccumulate = false },
        .ProxyCapacity   = 16ULL,
        .AssetCapacity   = 8ULL,
        .Readback        = {},
        .Feature         = {},
        .PathTracingShaders = MakeNullPathTracingShaders(),
    };
    const auto BadStart = StartWithTestDevice( BadBouncesRenderer, *DeviceResult, BadBouncesDesc );
    LUMEN_CHECK_HAS_ERROR( BadStart );
    LUMEN_CHECK_EQ( BadStart.Error().Code, ERendererError::InvalidDesc );

    FRenderer BadScaleRenderer;
    FRendererDesc BadScaleDesc{
        .SnapshotStream  = &Stream,
        .Extent          = { 32U, 32U, 1U },
        .NativeWindow    = {},
        .Backend         = ERendererBackend::Null,
        .CommandCapacity = 64ULL,
        .Shaders         = {},
        .Technique       = ERenderTechnique::PathTracing,
        .PathTracing     = { .MaxBounces = 8U, .TargetSamples = 0U, .RenderScale = 2.0F, .Exposure = 1.0F, .bAccumulate = false },
        .ProxyCapacity   = 16ULL,
        .AssetCapacity   = 8ULL,
        .Readback        = {},
        .Feature         = {},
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
        .SnapshotStream  = &Stream,
        .Extent          = { 32U, 32U, 1U },
        .NativeWindow    = {},
        .Backend         = ERendererBackend::Null,
        .CommandCapacity = 64ULL,
        .Shaders         = {},
        .Technique       = ERenderTechnique::PathTracing,
        .PathTracing     = { .MaxBounces = 4U, .TargetSamples = 3U, .RenderScale = 1.0F, .Exposure = 1.0F, .bAccumulate = true },
        .ProxyCapacity   = 16ULL,
        .AssetCapacity   = 8ULL,
        .Readback        = { 32ULL * 32ULL * 4ULL },
        .Feature         = {},
        .PathTracingShaders = MakeNullPathTracingShaders(),
    };
    LUMEN_CHECK_HAS_VALUE( StartWithTestDevice( Renderer, *DeviceResult, Desc ) );

    /**
     * INFO: A traced frame draws the trace stage, every wavelet pass of the denoiser, then the resolve.
     */
    constexpr UInt64 TracedFrameDraws = 2ULL + static_cast<UInt64>( PathTracing::DenoiseWaveletPassCount );

    RenderOneFrameAndWait( Renderer, 1ULL );
    Renderer.SwapStatusBuffers();
    LUMEN_CHECK_EQ( Renderer.GetStatus().ExtensionFrameCount, 1ULL );
    LUMEN_CHECK_EQ( Renderer.GetStatus().DrawCallCount, TracedFrameDraws );
    LUMEN_CHECK_FALSE( Renderer.GetStatus().bHasForwardPass );

    RenderOneFrameAndWait( Renderer, 2ULL );
    Renderer.SwapStatusBuffers();
    LUMEN_CHECK_EQ( Renderer.GetStatus().ExtensionFrameCount, 2ULL );

    RenderOneFrameAndWait( Renderer, 3ULL );
    Renderer.SwapStatusBuffers();
    LUMEN_CHECK_EQ( Renderer.GetStatus().ExtensionFrameCount, 3ULL );

    /**
     * INFO: Once TargetSamples is reached, tracing stops and ExtensionFrameCount stays frozen;
     *       only the resolve draw executes per frame.
     */
    RenderOneFrameAndWait( Renderer, 4ULL );
    Renderer.SwapStatusBuffers();
    LUMEN_CHECK_EQ( Renderer.GetStatus().ExtensionFrameCount, 3ULL );
    LUMEN_CHECK_EQ( Renderer.GetStatus().DrawCallCount, 3ULL * TracedFrameDraws + 1ULL );

    /**
     * INFO: Bumping environment generation keeps at most half the target of the old samples (one here), so
     *       tracing resumes on the next frame and the new lighting quickly outweighs the old.
     */
    FRenderEnvironment UpdatedEnv = InitialEnv;
    UpdatedEnv.Generation         = 2ULL;
    LUMEN_CHECK_HAS_VALUE( Renderer.RequestEnvironmentUpdate( UpdatedEnv ) );
    RenderOneFrameAndWait( Renderer, 5ULL );
    Renderer.SwapStatusBuffers();
    LUMEN_CHECK_EQ( Renderer.GetStatus().ExtensionFrameCount, 2ULL );

    /**
     * INFO: Moving the camera bounds the reprojected history the same way, without failing or dropping proxies.
     */
    LUMEN_CHECK_TRUE( PublishScene( Extractor, 6ULL, Maths::FVec3f{ 1.0F, 3.0F, 4.0F } ) );
    RenderOneFrameAndWait( Renderer, 6ULL );
    Renderer.SwapStatusBuffers();
    LUMEN_CHECK_EQ( Renderer.GetStatus().ExtensionFrameCount, 2ULL );
    LUMEN_CHECK_EQ( Renderer.GetStatus().ProxyCount, 1ULL );

    Renderer.RequestStop();
    Renderer.Join();
}

} // namespace Lumen

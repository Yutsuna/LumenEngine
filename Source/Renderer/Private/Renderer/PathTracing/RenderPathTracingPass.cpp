/**
 * @file RenderPathTracingPass.cpp
 * @brief Implements the private path tracing pass orchestrator.
 */

#include <Renderer/PathTracing/RenderPathTracingPass.hpp>

#include <RHI/Bindings/RHIBindingLayoutDesc.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPipelineLayoutDesc.hpp>
#include <RHI/Resources/RHISamplerDesc.hpp>
#include <RHI/Shaders/RHIShaderDesc.hpp>

#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/PathTracing/PathTracingCamera.hpp>
#include <Renderer/PathTracing/PathTracingSky.hpp>

#include <cstring>
#include <utility>

/**
 * Private
 */

namespace
{

constexpr Lumen::UInt32 FullscreenTriangleVertexCount = 3U;

/** Colour attachments of the trace stage, in LUMEN_PT_OUTPUT_* order. */
constexpr Lumen::TArray<Lumen::PathTracing::EPTTarget, 4U> TraceOutputs = {
    Lumen::PathTracing::EPTTarget::Color0,
    Lumen::PathTracing::EPTTarget::Geometry0,
    Lumen::PathTracing::EPTTarget::Albedo,
    Lumen::PathTracing::EPTTarget::Fast0,
};

/* */

/** @brief Whether two camera parameter blocks are bit-identical. */
inline Lumen::Bool SameCamera ( const Lumen::PathTracing::FPTCameraParams &InLeft,
                                const Lumen::PathTracing::FPTCameraParams &InRight ) noexcept
{
    return std::memcmp( &InLeft, &InRight, sizeof( Lumen::PathTracing::FPTCameraParams ) ) == 0;
}

/* */

/** @brief Points the rendering description at the given colour views, all cleared, over InExtent. */
void SetRenderingTargets ( Lumen::RHI::FRHIRenderingDesc &OutDesc,
                           const Lumen::TSpan<const Lumen::TSharedRef<Lumen::RHI::IRHITextureView>> InViews,
                           const Lumen::RHI::FRHIExtent3D &InExtent ) noexcept
{
    OutDesc.Area = Lumen::RHI::FRHIRect2D{ 0, 0, InExtent.Width, InExtent.Height };
    OutDesc.ColorAttachments.resize( InViews.size() );
    for ( Lumen::USize Index = 0ULL; Index < InViews.size(); ++Index )
    {
        Lumen::RHI::FRHIRenderingAttachment &Attachment = OutDesc.ColorAttachments[Index];
        Attachment.View                                 = InViews[Index];
        Attachment.LoadOp                               = Lumen::RHI::ERHIRenderingLoadOp::Clear;
        Attachment.StoreOp                              = Lumen::RHI::ERHIRenderingStoreOp::Store;
        Attachment.ClearValue                           = Lumen::RHI::FRHIColorClearValue{ .Color = { 0.0F, 0.0F, 0.0F, 0.0F } };
    }
}

/* */

/** @brief Bytes of one frame parameter block, as the inline constant range expects them. */
inline Lumen::TSpan<const Lumen::Byte> FrameBytes ( const Lumen::PathTracing::FPTFrameParams &InParams ) noexcept
{
    return { reinterpret_cast<const Lumen::Byte *>( &InParams ), sizeof( InParams ) };
}

/* */

Lumen::RHI::ERHIShaderFormat ToRHIShaderFormat ( const Lumen::ERenderShaderFormat InFormat ) noexcept
{
    switch ( InFormat )
    {
    case Lumen::ERenderShaderFormat::Source:
        return Lumen::RHI::ERHIShaderFormat::Source;
    case Lumen::ERenderShaderFormat::Bytecode:
        return Lumen::RHI::ERHIShaderFormat::PortableBytecode;
    case Lumen::ERenderShaderFormat::Null:
    default:
        return Lumen::RHI::ERHIShaderFormat::Null;
    }
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> ValidateShaderSet ( const Lumen::RHI::IRHIDevice &InDevice,
                                                                  const Lumen::FRenderPathTracingShaderSet &InShaders ) noexcept
{
    if ( InShaders.VertexBytecode.empty() or InShaders.AccumulatePixelBytecode.empty() or InShaders.ResolvePixelBytecode.empty() )
        [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                       "Path tracing pass requires compiled vertex, accumulate and resolve shaders." );
    }
    if ( InShaders.VertexEntryPoint.empty() or InShaders.AccumulateEntryPoint.empty() or InShaders.ResolveEntryPoint.empty() )
        [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                       "Path tracing shaders require valid entry point names." );
    }
    if ( InShaders.InlineConstantBytes < sizeof( Lumen::PathTracing::FPTFrameParams ) ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                       "Path tracing shader frame constant block is smaller than FPTFrameParams." );
    }
    if ( not InShaders.SceneBufferSlots.empty() and
         InShaders.SceneBufferSlots.size() != Lumen::PathTracing::SceneBufferSlotCount ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                       "Path tracing shader set has an invalid scene storage buffer slot count." );
    }

    const Lumen::RHI::ERHIShaderFormat Format = ToRHIShaderFormat( InShaders.Format );
    if ( not InDevice.GetCapabilities().Supports( Format ) ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::CapabilityUnsupported,
                                       "Active RHI device does not support the path tracing shader format." );
    }
    return {};
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIShader>, Lumen::FRendererError>
CreateStageShader ( Lumen::RHI::IRHIDevice &InDevice,
                    const Lumen::RHI::ERHIShaderStage InStage,
                    const Lumen::RHI::ERHIShaderFormat InFormat,
                    const Lumen::FString &InEntryPoint,
                    const Lumen::TSpan<const Lumen::Byte> InBytecode,
                    const Lumen::UInt32 InInlineConstantBytes ) noexcept
{
    Lumen::RHI::FRHIShaderReflection Reflection;
    Reflection.InlineConstantBytes = InInlineConstantBytes;

    const Lumen::RHI::FRHIShaderDesc Desc{
        .Bytecode   = InBytecode,
        .Stage      = InStage,
        .EntryPoint = InEntryPoint,
        .Format     = InFormat,
        .Reflection = std::move( Reflection ),
    };
    LUMEN_EXPECT( Shader, InDevice.CreateShader( Desc ) );
    return Shader;
}

/* */

/** @brief Binding layout of combined texture samplers on the given units, read by the pixel stage. */
template <Lumen::USize Count>
Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIBindingLayout>, Lumen::FRendererError>
CreateTextureLayout ( Lumen::RHI::IRHIDevice &InDevice, const Lumen::TArray<Lumen::UInt32, Count> &InSlots ) noexcept
{
    Lumen::RHI::FRHIBindingLayoutDesc LayoutDesc;
    LayoutDesc.Entries.reserve( Count );
    for ( const Lumen::UInt32 Slot : InSlots )
    {
        LayoutDesc.Entries.push_back( Lumen::RHI::FRHIBindingLayoutEntry{
            .Slot   = Slot,
            .Type   = Lumen::RHI::ERHIBindingType::CombinedTextureSampler,
            .Count  = 1U,
            .Stages = Lumen::RHI::ERHIShaderStage::Pixel,
        } );
    }
    LUMEN_EXPECT( Layout, InDevice.CreateBindingLayout( LayoutDesc ) );
    return Layout;
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIPipeline>, Lumen::FRendererError>
CreateFullscreenPipeline ( Lumen::RHI::IRHIDevice &InDevice,
                           const Lumen::TSharedRef<Lumen::RHI::IRHIShader> &InVertexShader,
                           const Lumen::TSharedRef<Lumen::RHI::IRHIShader> &InPixelShader,
                           const Lumen::TSharedRef<Lumen::RHI::IRHIPipelineLayout> &InLayout,
                           const Lumen::TSpan<const Lumen::RHI::ERHIFormat> InColorFormats ) noexcept
{
    Lumen::RHI::FRHIGraphicsPipelineDesc Desc;
    Desc.VertexShader         = InVertexShader;
    Desc.PixelShader          = InPixelShader;
    Desc.Layout               = InLayout;
    Desc.Topology             = Lumen::RHI::ERHIPrimitiveTopology::TriangleList;
    Desc.Rasterizer.Cull      = Lumen::RHI::ERHICullMode::None;
    Desc.Rasterizer.FrontFace = Lumen::RHI::ERHIFrontFace::CounterClockwise;
    for ( const Lumen::RHI::ERHIFormat Format : InColorFormats )
    {
        Desc.ColorFormats.push_back( Format );
    }

    LUMEN_EXPECT( Pipeline, InDevice.CreateGraphicsPipeline( Desc ) );
    return Pipeline;
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderPathTracingPass, Lumen::FRendererError>
Lumen::FRenderPathTracingPass::Create ( RHI::IRHIDevice &InDevice,
                                        const FPathTracingDesc &InDesc,
                                        const FRenderPathTracingShaderSet &InShaders,
                                        const RHI::FRHIExtent3D &InOutputExtent,
                                        const TOptional<Maths::FVec3f> &InInitialSkyOverride ) noexcept
{
    LUMEN_TRY( InDesc.Validate() );
    if ( not InOutputExtent.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Path tracing pass requires a valid output extent." );
    }
    LUMEN_TRY( ValidateShaderSet( InDevice, InShaders ) );

    TArray<UInt32, PathTracing::SceneBufferSlotCount> SceneSlots{};
    for ( USize Index = 0ULL; Index < PathTracing::SceneBufferSlotCount; ++Index )
    {
        SceneSlots[Index] = InShaders.SceneBufferSlots.empty() ? static_cast<UInt32>( Index ) : InShaders.SceneBufferSlots[Index];
    }

    LUMEN_EXPECT( CreatedPipelines, CreatePipelines( InDevice, InShaders, { SceneSlots.data(), SceneSlots.size() } ) );
    LUMEN_EXPECT( CreatedTargets,
                  PathTracing::FPTAccumulationTargets::Create( InDevice, InOutputExtent, InDesc.RenderScale,
                                                               PathTracing::FPTTargetLayouts{
                                                                   .HistoryLayout = CreatedPipelines.HistoryBindingLayout,
                                                                   .PostLayout    = CreatedPipelines.PostBindingLayout,
                                                                   .Sampler       = CreatedPipelines.NearestSampler,
                                                                   .HistorySlots  = InShaders.AccumulateTextureSlots,
                                                                   .PostSlots     = InShaders.ResolveTextureSlots,
                                                               } ) );
    LUMEN_EXPECT( CreatedSceneResources, PathTracing::FPTSceneGpuResources::Create( InDevice, CreatedPipelines.SceneBindingLayout,
                                                                                    { SceneSlots.data(), SceneSlots.size() } ) );

    return FRenderPathTracingPass( InDesc, InInitialSkyOverride, std::move( CreatedPipelines ), std::move( CreatedTargets ),
                                   std::move( CreatedSceneResources ) );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderPathTracingPass::Resize ( RHI::IRHIDevice &InDevice, const RHI::FRHIExtent3D &InOutputExtent ) noexcept
{
    if ( not InOutputExtent.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Path tracing resize requires a valid extent." );
    }

    Bool bResized = false;
    LUMEN_TRY( Targets.Resize( InDevice, InOutputExtent, bResized ) );
    if ( bResized )
    {
        Accumulation.ForceReset();
        HistoryCamera.Reset();
        bHasFilteredResult = false;
    }
    return {};
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError>
Lumen::FRenderPathTracingPass::Record ( RHI::IRHICommandList &InCommandList,
                                        RHI::IRHIDevice &InDevice,
                                        RHI::IRHIQueue &InQueue,
                                        const FRenderFrameInput &InFrame,
                                        const FRendererAssets &InAssets,
                                        const FRenderEnvironment &InEnvironment ) noexcept
{
    bTracedPendingSample = false;
    bFilteredPending     = false;

    LUMEN_TRY( Resize( InDevice, InFrame.Extent ) );
    LUMEN_EXPECT( bSceneChanged, SceneResources.SyncAndUploadIfNeeded( InDevice, InQueue, InFrame, InAssets ) );
    LUMEN_TRY( SceneResources.RecordBarriersIfNeeded( InCommandList ) );

    const FRenderCameraRecord *ActiveCamera = InFrame.Snapshot.FindActiveCamera();
    const PathTracing::FPTViewKey ViewKey{
        .bHasActiveCamera      = ActiveCamera != nullptr,
        .View                  = ActiveCamera != nullptr ? ActiveCamera->View : Maths::FMat4x4f::Identity(),
        .Projection            = ActiveCamera != nullptr ? ActiveCamera->Projection : Maths::FMat4x4f::Identity(),
        .EnvironmentGeneration = InEnvironment.Generation,
        .InternalExtent        = Targets.GetInternalExtent(),
        .MaxBounces            = Desc.MaxBounces,
        .bAccumulate           = Desc.bAccumulate,
        .SkyOverride           = UniformSkyOverride,
    };
    if ( Accumulation.Apply( ViewKey, bSceneChanged, Desc.bAccumulate, Desc.TargetSamples ) )
    {
        HistoryCamera.Reset();
    }

    const UInt32 CurrentSamples = Accumulation.GetSampleCount();
    const Bool bShouldTrace     = not Desc.bAccumulate or Desc.TargetSamples == 0U or CurrentSamples < Desc.TargetSamples;

    const Float32 OutputAspect = static_cast<Float32>( InFrame.Extent.Width ) / static_cast<Float32>( InFrame.Extent.Height );
    PendingCamera              = PathTracing::ExtractCameraParams( ActiveCamera, OutputAspect );
    const PathTracing::FPTFrameParams FrameParams = BuildFrameParams( InFrame, InEnvironment, PendingCamera, CurrentSamples );

    UInt32 DrawCount           = 0U;
    UInt32 ResolveHistoryIndex = Accumulation.GetLastWrittenIndex();

    if ( bShouldTrace )
    {
        const UInt32 WriteIndex = Accumulation.GetWriteIndex();
        LUMEN_TRY( RecordAccumulatePass( InCommandList, FrameParams, WriteIndex, Accumulation.GetReadIndex() ) );
        ResolveHistoryIndex  = WriteIndex;
        bTracedPendingSample = true;
        ++DrawCount;

        if ( Desc.bDenoise )
        {
            LUMEN_EXPECT( WaveletDraws, RecordWaveletPasses( InCommandList, FrameParams, WriteIndex ) );
            DrawCount += WaveletDraws;
            bFilteredPending = true;
        }
    }

    LUMEN_TRY( RecordResolvePass( InCommandList, InFrame, FrameParams, ResolveHistoryIndex ) );
    ++DrawCount;
    return DrawCount;
}

/* */

void Lumen::FRenderPathTracingPass::Commit ( FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( bTracedPendingSample )
    {
        HistoryCamera.Emplace( PendingCamera );
    }
    if ( bFilteredPending )
    {
        LastFilterIndex    = ( PathTracing::DenoiseWaveletPassCount - 1U ) & 1U;
        bHasFilteredResult = true;
    }
    Accumulation.Commit( Desc.bAccumulate, bTracedPendingSample );
    bTracedPendingSample            = false;
    bFilteredPending                = false;
    InOutStatus.ExtensionFrameCount = static_cast<UInt64>( Accumulation.GetSampleCount() );
}

/* */

void Lumen::FRenderPathTracingPass::SetUniformSkyOverrideForTest ( const TOptional<Maths::FVec3f> &InRadiance ) noexcept
{
    UniformSkyOverride = InRadiance;
    Accumulation.ForceReset();
    HistoryCamera.Reset();
}

/* */

Lumen::UInt32 Lumen::FRenderPathTracingPass::GetSampleCount () const noexcept
{
    return Accumulation.GetSampleCount();
}

/**
 * Private
 */

Lumen::FRenderPathTracingPass::FRenderPathTracingPass ( const FPathTracingDesc &InDesc,
                                                        const TOptional<Maths::FVec3f> &InInitialSkyOverride,
                                                        FPipelineState InPipelines,
                                                        PathTracing::FPTAccumulationTargets InTargets,
                                                        PathTracing::FPTSceneGpuResources InSceneResources ) noexcept
    : Desc( InDesc ), UniformSkyOverride( InInitialSkyOverride ), Pipelines( std::move( InPipelines ) ),
      Targets( std::move( InTargets ) ), SceneResources( std::move( InSceneResources ) )
{
    /* */
}

/* */

Lumen::TExpected<Lumen::FRenderPathTracingPass::FPipelineState, Lumen::FRendererError>
Lumen::FRenderPathTracingPass::CreatePipelines ( RHI::IRHIDevice &InDevice,
                                                 const FRenderPathTracingShaderSet &InShaders,
                                                 const TSpan<const UInt32> InSceneSlots ) noexcept
{
    const RHI::ERHIShaderFormat Format = ToRHIShaderFormat( InShaders.Format );

    LUMEN_EXPECT( VertexShader, CreateStageShader( InDevice, RHI::ERHIShaderStage::Vertex, Format, InShaders.VertexEntryPoint,
                                                   { InShaders.VertexBytecode.data(), InShaders.VertexBytecode.size() },
                                                   InShaders.InlineConstantBytes ) );
    LUMEN_EXPECT( AccumulateShader,
                  CreateStageShader( InDevice, RHI::ERHIShaderStage::Pixel, Format, InShaders.AccumulateEntryPoint,
                                     { InShaders.AccumulatePixelBytecode.data(), InShaders.AccumulatePixelBytecode.size() },
                                     InShaders.InlineConstantBytes ) );
    LUMEN_EXPECT( ResolveShader,
                  CreateStageShader( InDevice, RHI::ERHIShaderStage::Pixel, Format, InShaders.ResolveEntryPoint,
                                     { InShaders.ResolvePixelBytecode.data(), InShaders.ResolvePixelBytecode.size() },
                                     InShaders.InlineConstantBytes ) );

    RHI::FRHIBindingLayoutDesc SceneLayoutDesc;
    SceneLayoutDesc.Entries.reserve( InSceneSlots.size() );
    for ( const UInt32 Slot : InSceneSlots )
    {
        SceneLayoutDesc.Entries.push_back( RHI::FRHIBindingLayoutEntry{
            .Slot   = Slot,
            .Type   = RHI::ERHIBindingType::ReadOnlyBuffer,
            .Count  = 1U,
            .Stages = RHI::ERHIShaderStage::Pixel,
        } );
    }
    LUMEN_EXPECT( SceneLayout, InDevice.CreateBindingLayout( SceneLayoutDesc ) );
    LUMEN_EXPECT( HistoryLayout, CreateTextureLayout( InDevice, InShaders.AccumulateTextureSlots ) );
    LUMEN_EXPECT( PostLayout, CreateTextureLayout( InDevice, InShaders.ResolveTextureSlots ) );

    RHI::FRHISamplerDesc SamplerDesc;
    SamplerDesc.MinFilter = RHI::ERHISamplerFilter::Nearest;
    SamplerDesc.MagFilter = RHI::ERHISamplerFilter::Nearest;
    SamplerDesc.MipFilter = RHI::ERHISamplerFilter::Nearest;
    SamplerDesc.AddressU  = RHI::ERHISamplerAddressMode::ClampToEdge;
    SamplerDesc.AddressV  = RHI::ERHISamplerAddressMode::ClampToEdge;
    SamplerDesc.AddressW  = RHI::ERHISamplerAddressMode::ClampToEdge;
    LUMEN_EXPECT( Sampler, InDevice.CreateSampler( SamplerDesc ) );

    const RHI::FRHIInlineConstantRange FrameRange{
        .Offset = 0U,
        .Size   = InShaders.InlineConstantBytes,
        .Stages = RHI::ERHIShaderStage::AllGraphics,
    };

    RHI::FRHIPipelineLayoutDesc AccumulateLayoutDesc;
    AccumulateLayoutDesc.BindingLayouts.push_back( SceneLayout );
    AccumulateLayoutDesc.BindingLayouts.push_back( HistoryLayout );
    AccumulateLayoutDesc.InlineConstants.push_back( FrameRange );
    LUMEN_EXPECT( AccumulateLayout, InDevice.CreatePipelineLayout( AccumulateLayoutDesc ) );

    RHI::FRHIPipelineLayoutDesc PostLayoutDesc;
    PostLayoutDesc.BindingLayouts.push_back( PostLayout );
    PostLayoutDesc.InlineConstants.push_back( FrameRange );
    LUMEN_EXPECT( PostPipelineLayout, InDevice.CreatePipelineLayout( PostLayoutDesc ) );

    TArray<RHI::ERHIFormat, TraceOutputs.size()> TraceFormats{};
    for ( USize Index = 0ULL; Index < TraceOutputs.size(); ++Index )
    {
        TraceFormats[Index] = PathTracing::GetTargetFormat( TraceOutputs[Index] );
    }
    const RHI::ERHIFormat FilterFormat  = PathTracing::GetTargetFormat( PathTracing::EPTTarget::Filter0 );
    const RHI::ERHIFormat ResolveFormat = RHI::ERHIFormat::RGBA8Unorm;

    LUMEN_EXPECT( AccumulatePipe, CreateFullscreenPipeline( InDevice, VertexShader, AccumulateShader, AccumulateLayout,
                                                            { TraceFormats.data(), TraceFormats.size() } ) );
    LUMEN_EXPECT( FilterPipe, CreateFullscreenPipeline( InDevice, VertexShader, ResolveShader, PostPipelineLayout,
                                                        { &FilterFormat, 1ULL } ) );
    LUMEN_EXPECT( ResolvePipe, CreateFullscreenPipeline( InDevice, VertexShader, ResolveShader, PostPipelineLayout,
                                                         { &ResolveFormat, 1ULL } ) );

    return FPipelineState{
        .FullscreenVertexShader   = std::move( VertexShader ),
        .AccumulatePixelShader    = std::move( AccumulateShader ),
        .ResolvePixelShader       = std::move( ResolveShader ),
        .SceneBindingLayout       = std::move( SceneLayout ),
        .HistoryBindingLayout     = std::move( HistoryLayout ),
        .PostBindingLayout        = std::move( PostLayout ),
        .NearestSampler           = std::move( Sampler ),
        .AccumulatePipelineLayout = std::move( AccumulateLayout ),
        .PostPipelineLayout       = std::move( PostPipelineLayout ),
        .AccumulatePipeline       = std::move( AccumulatePipe ),
        .FilterPipeline           = std::move( FilterPipe ),
        .ResolvePipeline          = std::move( ResolvePipe ),
    };
}

/* */

Lumen::PathTracing::FPTFrameParams
Lumen::FRenderPathTracingPass::BuildFrameParams ( const FRenderFrameInput &InFrame,
                                                  const FRenderEnvironment &InEnvironment,
                                                  const PathTracing::FPTCameraParams &InCamera,
                                                  const UInt32 InCurrentSamples ) const noexcept
{
    const PathTracing::FPTEnvironmentParams EnvParams = PathTracing::BuildEnvironmentParams( InEnvironment, UniformSkyOverride );
    const RHI::FRHIExtent3D &InternalExtent           = Targets.GetInternalExtent();
    const PathTracing::FPTSceneCounts &Counts         = SceneResources.GetCounts();

    const Bool bHasHistory                       = Desc.bAccumulate and HistoryCamera.HasValue();
    const UInt32 HistoryCap                      = bHasHistory ? InCurrentSamples : 0U;
    const PathTracing::FPTCameraParams &Previous = bHasHistory ? *HistoryCamera : InCamera;
    UInt32 Flags = ( bHasHistory and not SameCamera( Previous, InCamera ) ) ? PathTracing::HistoryFlagCameraMoved : 0U;
    if ( bHasHistory and Accumulation.HasLightingChanged() )
    {
        Flags |= PathTracing::HistoryFlagLightingChanged;
    }
    const Float32 Exposure =
        Desc.bAutoExposure ? Desc.Exposure * PathTracing::EstimateEnvironmentExposure( EnvParams ) : Desc.Exposure;

    return PathTracing::FPTFrameParams{
        .Camera = InCamera,
        .History =
            {
                .PreviousPosition = Previous.Position,
                .HistoryCount     = HistoryCap,
                .PreviousForward  = Previous.Forward,
                .Flags            = Flags,
                .PreviousRight    = Previous.Right,
                .PaddingRight     = 0.0F,
            },
        .Sun    = EnvParams.Sun,
        .Sky    = EnvParams.Sky,
        .Clouds = EnvParams.Clouds,
        .Integrator =
            {
                .SampleIndex          = Accumulation.GetRngSeedCounter(),
                .MaxBounces           = Desc.MaxBounces,
                .RussianRouletteDepth = PathTracing::DefaultRussianRouletteDepth,
                .NodeCount            = Counts.NodeCount,
                .EmissiveCount        = Counts.EmissiveCount,
                .RayEpsilon           = PathTracing::DefaultRayEpsilon,
                .MaxRadiance          = PathTracing::DefaultMaxRadiance,
                .EmissivePower        = Counts.EmissivePower,
            },
        .Resolve =
            {
                .InternalExtentX = static_cast<Float32>( InternalExtent.Width ),
                .InternalExtentY = static_cast<Float32>( InternalExtent.Height ),
                .RenderScale     = static_cast<Float32>( InternalExtent.Width ) / static_cast<Float32>( InFrame.Extent.Width ),
                .Exposure        = Exposure,
            },
        .Denoise = PathTracing::FPTDenoiseParams{},
    };
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderPathTracingPass::RecordAccumulatePass ( RHI::IRHICommandList &InCommandList,
                                                      const PathTracing::FPTFrameParams &InFrameParams,
                                                      const UInt32 InWriteIndex,
                                                      const UInt32 InReadIndex ) noexcept
{
    using PathTracing::EPTTarget;
    using PathTracing::PingPongTarget;

    const TArray<EPTTarget, TraceOutputs.size()> Outputs = {
        PingPongTarget( EPTTarget::Color0, InWriteIndex ),
        PingPongTarget( EPTTarget::Geometry0, InWriteIndex ),
        EPTTarget::Albedo,
        PingPongTarget( EPTTarget::Fast0, InWriteIndex ),
    };
    for ( const EPTTarget Output : Outputs )
    {
        LUMEN_TRY( Targets.TransitionTo( InCommandList, Output, RHI::ERHIResourceState::RenderTarget ) );
    }
    LUMEN_TRY( Targets.TransitionTo( InCommandList, PingPongTarget( EPTTarget::Color0, InReadIndex ),
                                     RHI::ERHIResourceState::ShaderResource ) );
    LUMEN_TRY( Targets.TransitionTo( InCommandList, PingPongTarget( EPTTarget::Geometry0, InReadIndex ),
                                     RHI::ERHIResourceState::ShaderResource ) );
    LUMEN_TRY( Targets.TransitionTo( InCommandList, PingPongTarget( EPTTarget::Fast0, InReadIndex ),
                                     RHI::ERHIResourceState::ShaderResource ) );

    const TArray<TSharedRef<RHI::IRHITextureView>, TraceOutputs.size()> Views = {
        Targets.GetView( Outputs[0] ),
        Targets.GetView( Outputs[1] ),
        Targets.GetView( Outputs[2] ),
        Targets.GetView( Outputs[3] ),
    };
    SetRenderingTargets( RenderingDesc, { Views.data(), Views.size() }, Targets.GetInternalExtent() );
    LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
    LUMEN_TRY( InCommandList.SetPipeline( Pipelines.AccumulatePipeline ) );
    LUMEN_TRY( InCommandList.SetBindingSet( 0U, SceneResources.GetBindingSet() ) );
    LUMEN_TRY( InCommandList.SetBindingSet( 1U, Targets.GetHistoryBindingSet( InReadIndex ) ) );
    LUMEN_TRY( InCommandList.SetInlineConstants( RHI::ERHIShaderStage::AllGraphics, 0U, FrameBytes( InFrameParams ) ) );
    LUMEN_TRY( InCommandList.Draw( RHI::FRHIDrawArguments{ .VertexCount = FullscreenTriangleVertexCount } ) );
    LUMEN_TRY( InCommandList.EndRendering() );

    for ( const EPTTarget Output : Outputs )
    {
        LUMEN_TRY( Targets.TransitionTo( InCommandList, Output, RHI::ERHIResourceState::ShaderResource ) );
    }
    return {};
}

/* */

Lumen::TExpected<Lumen::UInt32, Lumen::FRendererError> Lumen::FRenderPathTracingPass::RecordWaveletPasses (
    RHI::IRHICommandList &InCommandList, const PathTracing::FPTFrameParams &InFrameParams, const UInt32 InHistoryIndex ) noexcept
{
    using PathTracing::EPTPostPass;
    using PathTracing::EPTTarget;

    PathTracing::FPTFrameParams PassParams = InFrameParams;
    for ( UInt32 Pass = 0U; Pass < PathTracing::DenoiseWaveletPassCount; ++Pass )
    {
        const UInt32 OutputIndex                     = Pass & 1U;
        const EPTTarget Output                       = PathTracing::PingPongTarget( EPTTarget::Filter0, OutputIndex );
        const TSharedRef<RHI::IRHIBindingSet> &Input = Pass == 0U
                                                           ? Targets.GetAccumulatedBindingSet( InHistoryIndex )
                                                           : Targets.GetFilteredBindingSet( OutputIndex ^ 1U, InHistoryIndex );

        PassParams.Denoise = PathTracing::FPTDenoiseParams{
            .Pass           = static_cast<UInt32>( Pass == 0U ? EPTPostPass::FirstWavelet : EPTPostPass::Wavelet ),
            .StepWidth      = static_cast<Float32>( 1U << Pass ),
            .LuminanceSigma = PathTracing::DenoiseLuminanceSigma,
            .PaddingA       = 0.0F,
        };

        LUMEN_TRY( Targets.TransitionTo( InCommandList, Output, RHI::ERHIResourceState::RenderTarget ) );
        const TSharedRef<RHI::IRHITextureView> &View = Targets.GetView( Output );
        SetRenderingTargets( RenderingDesc, { &View, 1ULL }, Targets.GetInternalExtent() );
        LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
        LUMEN_TRY( InCommandList.SetPipeline( Pipelines.FilterPipeline ) );
        LUMEN_TRY( InCommandList.SetBindingSet( 0U, Input ) );
        LUMEN_TRY( InCommandList.SetInlineConstants( RHI::ERHIShaderStage::AllGraphics, 0U, FrameBytes( PassParams ) ) );
        LUMEN_TRY( InCommandList.Draw( RHI::FRHIDrawArguments{ .VertexCount = FullscreenTriangleVertexCount } ) );
        LUMEN_TRY( InCommandList.EndRendering() );
        LUMEN_TRY( Targets.TransitionTo( InCommandList, Output, RHI::ERHIResourceState::ShaderResource ) );
    }
    return PathTracing::DenoiseWaveletPassCount;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderPathTracingPass::RecordResolvePass ( RHI::IRHICommandList &InCommandList,
                                                   const FRenderFrameInput &InFrame,
                                                   const PathTracing::FPTFrameParams &InFrameParams,
                                                   const UInt32 InHistoryIndex ) noexcept
{
    using PathTracing::EPTPostPass;
    using PathTracing::EPTTarget;

    const Bool bFiltered     = Desc.bDenoise and ( bFilteredPending or bHasFilteredResult );
    const UInt32 FilterIndex = bFilteredPending ? ( ( PathTracing::DenoiseWaveletPassCount - 1U ) & 1U ) : LastFilterIndex;

    LUMEN_TRY( Targets.TransitionTo( InCommandList, PathTracing::PingPongTarget( EPTTarget::Color0, InHistoryIndex ),
                                     RHI::ERHIResourceState::ShaderResource ) );
    LUMEN_TRY( Targets.TransitionTo( InCommandList, PathTracing::PingPongTarget( EPTTarget::Geometry0, InHistoryIndex ),
                                     RHI::ERHIResourceState::ShaderResource ) );
    LUMEN_TRY( Targets.TransitionTo( InCommandList, EPTTarget::Albedo, RHI::ERHIResourceState::ShaderResource ) );
    LUMEN_TRY( Targets.TransitionTo( InCommandList, PathTracing::PingPongTarget( EPTTarget::Filter0, FilterIndex ),
                                     RHI::ERHIResourceState::ShaderResource ) );

    PathTracing::FPTFrameParams PassParams = InFrameParams;
    PassParams.Denoise.Pass = static_cast<UInt32>( bFiltered ? EPTPostPass::ResolveFiltered : EPTPostPass::ResolveAccumulated );
    const TSharedRef<RHI::IRHIBindingSet> &Input = bFiltered ? Targets.GetFilteredBindingSet( FilterIndex, InHistoryIndex )
                                                             : Targets.GetAccumulatedBindingSet( InHistoryIndex );

    LUMEN_EXPECT( Plan, BarrierCache.GetOrResolve( InFrame.Texture ) );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::BeforePass, InCommandList ) );
    RenderingDesc.ColorAttachments.resize( 1ULL );
    SetRenderingTarget( RenderingDesc, InFrame.View, InFrame.Extent, InFrame.Clear );
    LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
    LUMEN_TRY( InCommandList.SetPipeline( Pipelines.ResolvePipeline ) );
    LUMEN_TRY( InCommandList.SetBindingSet( 0U, Input ) );
    LUMEN_TRY( InCommandList.SetInlineConstants( RHI::ERHIShaderStage::AllGraphics, 0U, FrameBytes( PassParams ) ) );
    LUMEN_TRY( InCommandList.Draw( RHI::FRHIDrawArguments{ .VertexCount = FullscreenTriangleVertexCount } ) );
    LUMEN_TRY( InCommandList.EndRendering() );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::AfterPass, InCommandList ) );
    return {};
}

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

#include <utility>

/**
 * Private
 */

namespace
{

constexpr Lumen::UInt32 FullscreenTriangleVertexCount = 3U;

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
    if ( InShaders.AccumulateHistorySlot != InShaders.ResolveAccumulationSlot ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                       "Accumulate and resolve shaders must share the same accumulation texture binding slot." );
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

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIPipeline>, Lumen::FRendererError>
CreateFullscreenPipeline ( Lumen::RHI::IRHIDevice &InDevice,
                           const Lumen::TSharedRef<Lumen::RHI::IRHIShader> &InVertexShader,
                           const Lumen::TSharedRef<Lumen::RHI::IRHIShader> &InPixelShader,
                           const Lumen::TSharedRef<Lumen::RHI::IRHIPipelineLayout> &InLayout,
                           const Lumen::RHI::ERHIFormat InColorFormat ) noexcept
{
    Lumen::RHI::FRHIGraphicsPipelineDesc Desc;
    Desc.VertexShader         = InVertexShader;
    Desc.PixelShader          = InPixelShader;
    Desc.Layout               = InLayout;
    Desc.Topology             = Lumen::RHI::ERHIPrimitiveTopology::TriangleList;
    Desc.Rasterizer.Cull      = Lumen::RHI::ERHICullMode::None;
    Desc.Rasterizer.FrontFace = Lumen::RHI::ERHIFrontFace::CounterClockwise;
    Desc.ColorFormats.push_back( InColorFormat );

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

    LUMEN_EXPECT( CreatedPipelines, CreatePipelines( InDevice, InShaders, { SceneSlots.data(), SceneSlots.size() },
                                                     InShaders.AccumulateHistorySlot ) );
    LUMEN_EXPECT( CreatedTargets, PathTracing::FPTAccumulationTargets::Create(
                                      InDevice, InOutputExtent, InDesc.RenderScale, CreatedPipelines.TextureBindingLayout,
                                      CreatedPipelines.NearestSampler, InShaders.AccumulateHistorySlot ) );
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
        .Exposure              = Desc.Exposure,
        .MaxBounces            = Desc.MaxBounces,
        .bAccumulate           = Desc.bAccumulate,
        .SkyOverride           = UniformSkyOverride,
    };
    static_cast<void>( Accumulation.Apply( ViewKey, bSceneChanged, Desc.bAccumulate ) );

    const UInt32 CurrentSamples = Accumulation.GetSampleCount();
    const Bool bShouldTrace     = not Desc.bAccumulate or Desc.TargetSamples == 0U or CurrentSamples < Desc.TargetSamples;

    const PathTracing::FPTFrameParams FrameParams = BuildFrameParams( InFrame, InEnvironment, CurrentSamples );
    const TSpan<const Byte> FrameBytes{ reinterpret_cast<const Byte *>( &FrameParams ), sizeof( FrameParams ) };

    UInt32 DrawCount        = 0U;
    UInt32 ResolveReadIndex = Accumulation.GetLastWrittenIndex();

    if ( bShouldTrace )
    {
        const UInt32 WriteIndex = Accumulation.GetWriteIndex();
        const UInt32 ReadIndex  = Accumulation.GetReadIndex();
        LUMEN_TRY( RecordAccumulatePass( InCommandList, FrameBytes, WriteIndex, ReadIndex ) );
        ResolveReadIndex     = WriteIndex;
        bTracedPendingSample = true;
        ++DrawCount;
    }

    LUMEN_TRY( RecordResolvePass( InCommandList, InFrame, FrameBytes, ResolveReadIndex ) );
    ++DrawCount;
    return DrawCount;
}

/* */

void Lumen::FRenderPathTracingPass::Commit ( FRenderFrameStatus &InOutStatus ) noexcept
{
    Accumulation.Commit( Desc.bAccumulate, bTracedPendingSample );
    bTracedPendingSample            = false;
    InOutStatus.ExtensionFrameCount = static_cast<UInt64>( Accumulation.GetSampleCount() );
}

/* */

void Lumen::FRenderPathTracingPass::SetUniformSkyOverrideForTest ( const TOptional<Maths::FVec3f> &InRadiance ) noexcept
{
    UniformSkyOverride = InRadiance;
    Accumulation.ForceReset();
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
                                                 const TSpan<const UInt32> InSceneSlots,
                                                 const UInt32 InTextureSlot ) noexcept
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

    RHI::FRHIBindingLayoutDesc TextureLayoutDesc;
    TextureLayoutDesc.Entries.push_back( RHI::FRHIBindingLayoutEntry{
        .Slot   = InTextureSlot,
        .Type   = RHI::ERHIBindingType::CombinedTextureSampler,
        .Count  = 1U,
        .Stages = RHI::ERHIShaderStage::Pixel,
    } );
    LUMEN_EXPECT( TextureLayout, InDevice.CreateBindingLayout( TextureLayoutDesc ) );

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
    AccumulateLayoutDesc.BindingLayouts.push_back( TextureLayout );
    AccumulateLayoutDesc.InlineConstants.push_back( FrameRange );
    LUMEN_EXPECT( AccumulateLayout, InDevice.CreatePipelineLayout( AccumulateLayoutDesc ) );

    RHI::FRHIPipelineLayoutDesc ResolveLayoutDesc;
    ResolveLayoutDesc.BindingLayouts.push_back( TextureLayout );
    ResolveLayoutDesc.InlineConstants.push_back( FrameRange );
    LUMEN_EXPECT( ResolveLayout, InDevice.CreatePipelineLayout( ResolveLayoutDesc ) );

    LUMEN_EXPECT( AccumulatePipe, CreateFullscreenPipeline( InDevice, VertexShader, AccumulateShader, AccumulateLayout,
                                                            RHI::ERHIFormat::RGBA32Float ) );
    LUMEN_EXPECT( ResolvePipe,
                  CreateFullscreenPipeline( InDevice, VertexShader, ResolveShader, ResolveLayout, RHI::ERHIFormat::RGBA8Unorm ) );

    return FPipelineState{
        .FullscreenVertexShader   = std::move( VertexShader ),
        .AccumulatePixelShader    = std::move( AccumulateShader ),
        .ResolvePixelShader       = std::move( ResolveShader ),
        .SceneBindingLayout       = std::move( SceneLayout ),
        .TextureBindingLayout     = std::move( TextureLayout ),
        .NearestSampler           = std::move( Sampler ),
        .AccumulatePipelineLayout = std::move( AccumulateLayout ),
        .ResolvePipelineLayout    = std::move( ResolveLayout ),
        .AccumulatePipeline       = std::move( AccumulatePipe ),
        .ResolvePipeline          = std::move( ResolvePipe ),
    };
}

/* */

Lumen::PathTracing::FPTFrameParams Lumen::FRenderPathTracingPass::BuildFrameParams (
    const FRenderFrameInput &InFrame, const FRenderEnvironment &InEnvironment, const UInt32 InCurrentSamples ) const noexcept
{
    const FRenderCameraRecord *ActiveCamera = InFrame.Snapshot.FindActiveCamera();
    const Float32 OutputAspect = static_cast<Float32>( InFrame.Extent.Width ) / static_cast<Float32>( InFrame.Extent.Height );
    const PathTracing::FPTEnvironmentParams EnvParams = PathTracing::BuildEnvironmentParams( InEnvironment, UniformSkyOverride );
    const RHI::FRHIExtent3D &InternalExtent           = Targets.GetInternalExtent();

    return PathTracing::FPTFrameParams{
        .Camera = PathTracing::ExtractCameraParams( ActiveCamera, OutputAspect ),
        .Sun    = EnvParams.Sun,
        .Sky    = EnvParams.Sky,
        .Clouds = EnvParams.Clouds,
        .Integrator =
            {
                .SampleIndex          = Accumulation.GetRngSeedCounter(),
                .HistoryCount         = Desc.bAccumulate ? InCurrentSamples : 0U,
                .MaxBounces           = Desc.MaxBounces,
                .RussianRouletteDepth = PathTracing::DefaultRussianRouletteDepth,
                .RayEpsilon           = PathTracing::DefaultRayEpsilon,
                .MaxRadiance          = PathTracing::DefaultMaxRadiance,
                .PaddingA             = 0.0F,
                .PaddingB             = 0.0F,
            },
        .Scene = SceneResources.GetCounts(),
        .Resolve =
            {
                .InternalExtentX = static_cast<Float32>( InternalExtent.Width ),
                .InternalExtentY = static_cast<Float32>( InternalExtent.Height ),
                .RenderScale     = static_cast<Float32>( InternalExtent.Width ) / static_cast<Float32>( InFrame.Extent.Width ),
                .Exposure        = Desc.Exposure,
            },
    };
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderPathTracingPass::RecordAccumulatePass ( RHI::IRHICommandList &InCommandList,
                                                      const TSpan<const Byte> InFrameBytes,
                                                      const UInt32 InWriteIndex,
                                                      const UInt32 InReadIndex ) noexcept
{
    const USize WriteSlot = static_cast<USize>( InWriteIndex );
    const USize ReadSlot  = static_cast<USize>( InReadIndex );

    LUMEN_TRY( Targets.TransitionTo( InCommandList, WriteSlot, RHI::ERHIResourceState::RenderTarget ) );
    LUMEN_TRY( Targets.TransitionTo( InCommandList, ReadSlot, RHI::ERHIResourceState::ShaderResource ) );

    SetRenderingTarget( RenderingDesc, Targets.GetView( WriteSlot ), Targets.GetInternalExtent(),
                        RHI::FRHIColorClearValue{ .Color = { 0.0F, 0.0F, 0.0F, 1.0F } } );
    LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
    LUMEN_TRY( InCommandList.SetPipeline( Pipelines.AccumulatePipeline ) );
    LUMEN_TRY( InCommandList.SetBindingSet( 0U, SceneResources.GetBindingSet() ) );
    LUMEN_TRY( InCommandList.SetBindingSet( 1U, Targets.GetBindingSet( ReadSlot ) ) );
    LUMEN_TRY( InCommandList.SetInlineConstants( RHI::ERHIShaderStage::AllGraphics, 0U, InFrameBytes ) );
    LUMEN_TRY( InCommandList.Draw( RHI::FRHIDrawArguments{ .VertexCount = FullscreenTriangleVertexCount } ) );
    LUMEN_TRY( InCommandList.EndRendering() );

    LUMEN_TRY( Targets.TransitionTo( InCommandList, WriteSlot, RHI::ERHIResourceState::ShaderResource ) );
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderPathTracingPass::RecordResolvePass ( RHI::IRHICommandList &InCommandList,
                                                   const FRenderFrameInput &InFrame,
                                                   const TSpan<const Byte> InFrameBytes,
                                                   const UInt32 InResolveReadIndex ) noexcept
{
    const USize ReadSlot = static_cast<USize>( InResolveReadIndex );

    LUMEN_TRY( Targets.TransitionTo( InCommandList, ReadSlot, RHI::ERHIResourceState::ShaderResource ) );

    LUMEN_EXPECT( Plan, BarrierCache.GetOrResolve( InFrame.Texture ) );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::BeforePass, InCommandList ) );
    SetRenderingTarget( RenderingDesc, InFrame.View, InFrame.Extent, InFrame.Clear );
    LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
    LUMEN_TRY( InCommandList.SetPipeline( Pipelines.ResolvePipeline ) );
    LUMEN_TRY( InCommandList.SetBindingSet( 0U, Targets.GetBindingSet( ReadSlot ) ) );
    LUMEN_TRY( InCommandList.SetInlineConstants( RHI::ERHIShaderStage::AllGraphics, 0U, InFrameBytes ) );
    LUMEN_TRY( InCommandList.Draw( RHI::FRHIDrawArguments{ .VertexCount = FullscreenTriangleVertexCount } ) );
    LUMEN_TRY( InCommandList.EndRendering() );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::AfterPass, InCommandList ) );
    return {};
}

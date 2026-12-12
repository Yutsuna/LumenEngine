/**
 * @file RenderPathTracingPass.cpp
 * @brief Implements the private unidirectional path tracing pass.
 */

#include <Renderer/PathTracing/RenderPathTracingPass.hpp>

#include <Core/EnumFlags.hpp>
#include <Logging/Logger.hpp>
#include <Maths/Scalar.hpp>
#include <String/StringUtils.hpp>
#include <Templates/Pair.hpp>

#include <RHI/Bindings/RHIBindingLayoutDesc.hpp>
#include <RHI/Bindings/RHIBindingWrite.hpp>
#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Commands/RHITransition.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Memory/IRHIUploadAllocator.hpp>
#include <RHI/Memory/RHIMemoryClass.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPipelineLayoutDesc.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Queue/RHISubmitDesc.hpp>
#include <RHI/Resources/RHIBufferDesc.hpp>
#include <RHI/Resources/RHISamplerDesc.hpp>
#include <RHI/Resources/RHITextureDesc.hpp>
#include <RHI/Resources/RHITextureViewDesc.hpp>
#include <RHI/Shaders/RHIShaderDesc.hpp>
#include <RHI/Utilities/RHICheckedMath.hpp>

#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RendererAssets.hpp>
#include <Renderer/Frame/RenderAssetRegistry.hpp>
#include <Renderer/Frame/RenderScopedUploadRange.hpp>
#include <Renderer/PathTracing/PathTracingCamera.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>
#include <Renderer/PathTracing/PathTracingShaderLoader.hpp>
#include <Renderer/PathTracing/PathTracingSky.hpp>

#include <cstring>
#include <utility>

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogRenderPathTracingPass, "RenderPathTracingPass" );

/** @brief Guaranteed SSBO fallback limit when a backend reports 0 (e.g. Null test device). */
inline constexpr Lumen::UInt64 DefaultMaxStorageBufferBytes = 16ULL * 1024ULL * 1024ULL;
inline constexpr Lumen::UInt64 MinimumDummyBufferBytes      = 16ULL;
inline constexpr Lumen::Float32 DefaultRayEpsilon           = 1.0e-4F;
inline constexpr Lumen::Float32 DefaultMaxRadiance          = 32.0F;
inline constexpr Lumen::UInt32 DefaultRussianRouletteDepth  = 3U;

/* */

struct FStorageBufferSpec final
{
    Lumen::UInt32 Slot          = 0U;
    const void *Data            = nullptr;
    Lumen::UInt64 ByteSize      = 0ULL;
    const Lumen::AnsiChar *Name = "";
};

/* */

[[nodiscard]] Lumen::TExpected<Lumen::RHI::ERHIShaderFormat, Lumen::FRendererError>
SelectShaderFormat ( const Lumen::RHI::IRHIDevice &InDevice ) noexcept
{
    const Lumen::RHI::FRHICapabilities &Capabilities = InDevice.GetCapabilities();
    if ( Capabilities.Supports( Lumen::RHI::ERHIShaderFormat::Source ) )
    {
        return Lumen::RHI::ERHIShaderFormat::Source;
    }
    if ( Capabilities.Supports( Lumen::RHI::ERHIShaderFormat::Null ) )
    {
        return Lumen::RHI::ERHIShaderFormat::Null;
    }
    return Lumen::RendererFailure( Lumen::ERendererError::CapabilityUnsupported,
                                   "Path tracing requires GLSL source or Null shader support." );
}

/* */

[[nodiscard]] Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIShader>, Lumen::FRendererError>
CreateStageShader ( Lumen::RHI::IRHIDevice &InDevice,
                    const Lumen::RHI::ERHIShaderStage InStage,
                    const Lumen::RHI::ERHIShaderFormat InFormat,
                    const Lumen::FString &InSource ) noexcept
{
    Lumen::RHI::FRHIShaderReflection Reflection;
    Reflection.InlineConstantBytes = static_cast<Lumen::UInt32>( sizeof( Lumen::PathTracing::FPTFrameParams ) );

    const Lumen::RHI::FRHIShaderDesc Desc{
        .Bytecode   = { reinterpret_cast<const Lumen::Byte *>( InSource.data() ), InSource.size() },
        .Stage      = InStage,
        .EntryPoint = "main",
        .Format     = InFormat,
        .Reflection = std::move( Reflection ),
    };
    LUMEN_EXPECT( Shader, InDevice.CreateShader( Desc ) );
    return Shader;
}

/* */

[[nodiscard]] Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIPipeline>, Lumen::FRendererError>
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

/* */

[[nodiscard]] Lumen::UInt32
FindOrAppendMaterialSurface ( Lumen::TVector<Lumen::TPair<Lumen::FRenderMaterialId, Lumen::UInt32>> &InOutMap,
                              Lumen::TVector<Lumen::FSurfaceDesc> &InOutSurfaces,
                              const Lumen::FRenderMaterialAsset &InMaterial ) noexcept
{
    for ( const auto &Entry : InOutMap )
    {
        if ( Entry.first == InMaterial.Id )
        {
            return Entry.second;
        }
    }
    const Lumen::UInt32 SurfaceIndex = static_cast<Lumen::UInt32>( InOutSurfaces.size() );
    InOutSurfaces.push_back( *InMaterial.Surface );
    InOutMap.emplace_back( InMaterial.Id, SurfaceIndex );
    return SurfaceIndex;
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderPathTracingPass, Lumen::FRendererError>
Lumen::FRenderPathTracingPass::Create ( RHI::IRHIDevice &InDevice,
                                        const FPathTracingDesc &InDesc,
                                        const RHI::FRHIExtent3D &InOutputExtent,
                                        const TOptional<Maths::FVec3f> &InInitialSkyOverride ) noexcept
{
    LUMEN_TRY( InDesc.Validate() );
    if ( not InOutputExtent.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Path tracing pass requires a valid output extent." );
    }

    LUMEN_EXPECT( ShaderFormat, SelectShaderFormat( InDevice ) );
    LUMEN_EXPECT( Sources, PathTracing::LoadPathTracingShaderSources() );

    FRenderPathTracingPass Pass;
    Pass.Desc               = InDesc;
    Pass.InternalExtent     = ComputeInternalExtent( InOutputExtent, InDesc.RenderScale );
    Pass.UniformSkyOverride = InInitialSkyOverride;

    LUMEN_EXPECT( VertexShader, CreateStageShader( InDevice, RHI::ERHIShaderStage::Vertex, ShaderFormat, Sources.VertexSource ) );
    LUMEN_EXPECT( AccumulateShader,
                  CreateStageShader( InDevice, RHI::ERHIShaderStage::Pixel, ShaderFormat, Sources.AccumulatePixelSource ) );
    LUMEN_EXPECT( ResolveShader,
                  CreateStageShader( InDevice, RHI::ERHIShaderStage::Pixel, ShaderFormat, Sources.ResolvePixelSource ) );

    Pass.FullscreenVertexShader.Emplace( VertexShader );
    Pass.AccumulatePixelShader.Emplace( AccumulateShader );
    Pass.ResolvePixelShader.Emplace( ResolveShader );

    RHI::FRHIBindingLayoutDesc SceneLayoutDesc;
    const UInt32 SceneSlots[] = {
        PathTracing::BindingNodes,         PathTracing::BindingTriangles, PathTracing::BindingNormals,
        PathTracing::BindingNormalIndices, PathTracing::BindingSurfaces,  PathTracing::BindingEmissives,
    };
    for ( const UInt32 Slot : SceneSlots )
    {
        SceneLayoutDesc.Entries.push_back( RHI::FRHIBindingLayoutEntry{
            .Slot   = Slot,
            .Type   = RHI::ERHIBindingType::ReadOnlyBuffer,
            .Count  = 1U,
            .Stages = RHI::ERHIShaderStage::Pixel,
        } );
    }
    LUMEN_EXPECT( SceneLayout, InDevice.CreateBindingLayout( SceneLayoutDesc ) );
    Pass.SceneBindingLayout.Emplace( SceneLayout );

    RHI::FRHIBindingLayoutDesc TextureLayoutDesc;
    TextureLayoutDesc.Entries.push_back( RHI::FRHIBindingLayoutEntry{
        .Slot   = PathTracing::BindingHistoryTexture,
        .Type   = RHI::ERHIBindingType::CombinedTextureSampler,
        .Count  = 1U,
        .Stages = RHI::ERHIShaderStage::Pixel,
    } );
    LUMEN_EXPECT( TextureLayout, InDevice.CreateBindingLayout( TextureLayoutDesc ) );
    Pass.TextureBindingLayout.Emplace( TextureLayout );

    RHI::FRHISamplerDesc SamplerDesc;
    SamplerDesc.MinFilter = RHI::ERHISamplerFilter::Nearest;
    SamplerDesc.MagFilter = RHI::ERHISamplerFilter::Nearest;
    SamplerDesc.MipFilter = RHI::ERHISamplerFilter::Nearest;
    SamplerDesc.AddressU  = RHI::ERHISamplerAddressMode::ClampToEdge;
    SamplerDesc.AddressV  = RHI::ERHISamplerAddressMode::ClampToEdge;
    SamplerDesc.AddressW  = RHI::ERHISamplerAddressMode::ClampToEdge;
    LUMEN_EXPECT( Sampler, InDevice.CreateSampler( SamplerDesc ) );
    Pass.NearestSampler.Emplace( Sampler );

    const RHI::FRHIInlineConstantRange FrameRange{
        .Offset = 0U,
        .Size   = static_cast<UInt32>( sizeof( PathTracing::FPTFrameParams ) ),
        .Stages = RHI::ERHIShaderStage::AllGraphics,
    };

    RHI::FRHIPipelineLayoutDesc AccumulateLayoutDesc;
    AccumulateLayoutDesc.BindingLayouts.push_back( SceneLayout );
    AccumulateLayoutDesc.BindingLayouts.push_back( TextureLayout );
    AccumulateLayoutDesc.InlineConstants.push_back( FrameRange );
    LUMEN_EXPECT( AccumulateLayout, InDevice.CreatePipelineLayout( AccumulateLayoutDesc ) );
    Pass.AccumulatePipelineLayout.Emplace( AccumulateLayout );

    RHI::FRHIPipelineLayoutDesc ResolveLayoutDesc;
    ResolveLayoutDesc.BindingLayouts.push_back( TextureLayout );
    ResolveLayoutDesc.InlineConstants.push_back( FrameRange );
    LUMEN_EXPECT( ResolveLayout, InDevice.CreatePipelineLayout( ResolveLayoutDesc ) );
    Pass.ResolvePipelineLayout.Emplace( ResolveLayout );

    LUMEN_EXPECT( AccumulatePipe, CreateFullscreenPipeline( InDevice, VertexShader, AccumulateShader, AccumulateLayout,
                                                            RHI::ERHIFormat::RGBA32Float ) );
    LUMEN_EXPECT( ResolvePipe,
                  CreateFullscreenPipeline( InDevice, VertexShader, ResolveShader, ResolveLayout, RHI::ERHIFormat::RGBA8Unorm ) );

    Pass.AccumulatePipeline.Emplace( std::move( AccumulatePipe ) );
    Pass.ResolvePipeline.Emplace( std::move( ResolvePipe ) );

    LUMEN_TRY( CreateAccumulationTargets( InDevice, Pass.InternalExtent, TextureLayout, Sampler, Pass.AccumulationTargets ) );

    LUMEN_EXPECT( EmptySceneSet, InDevice.CreateBindingSet( SceneLayout ) );
    Pass.SceneBuffers.BindingSet.Emplace( std::move( EmptySceneSet ) );

    return Pass;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderPathTracingPass::Resize ( RHI::IRHIDevice &InDevice, const RHI::FRHIExtent3D &InOutputExtent ) noexcept
{
    if ( not InOutputExtent.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Path tracing resize requires a valid extent." );
    }

    const RHI::FRHIExtent3D NewInternal = ComputeInternalExtent( InOutputExtent, Desc.RenderScale );
    if ( NewInternal == InternalExtent )
    {
        return {};
    }

    const TSharedRef<RHI::IRHIBindingLayout> TextureLayout = *TextureBindingLayout;
    const TSharedRef<RHI::IRHISampler> Sampler             = *NearestSampler;

    TArray<FAccumulationTarget, 2U> NewTargets{};
    LUMEN_TRY( CreateAccumulationTargets( InDevice, NewInternal, TextureLayout, Sampler, NewTargets ) );

    AccumulationTargets = std::move( NewTargets );
    InternalExtent      = NewInternal;
    Accumulation.ForceReset();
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

    const RHI::FRHIExtent3D ExpectedInternal = ComputeInternalExtent( InFrame.Extent, Desc.RenderScale );
    if ( ExpectedInternal != InternalExtent )
    {
        LUMEN_TRY( Resize( InDevice, InFrame.Extent ) );
    }

    const Bool bSceneChanged =
        Accumulation.UpdateSceneKey( InFrame.Snapshot.Meshes, InFrame.Snapshot.Transforms, InAssets.GetRevision() );
    if ( bSceneChanged or not SceneBuffers.Buffers[0ULL].HasValue() )
    {
        LUMEN_TRY( RebuildScene( InDevice, InQueue, InFrame, InAssets ) );
    }

    if ( SceneBuffers.bNeedsBarrier )
    {
        TArray<RHI::FRHITransition, 6U> Transitions{};
        for ( USize Index = 0ULL; Index < 6ULL; ++Index )
        {
            Transitions[Index] = RHI::FRHIBufferTransition{
                .Buffer           = *SceneBuffers.Buffers[Index],
                .Before           = RHI::ERHIResourceState::Common,
                .After            = RHI::ERHIResourceState::ShaderResource,
                .SourceQueue      = RHI::ERHIQueueType::Graphics,
                .DestinationQueue = RHI::ERHIQueueType::Graphics,
            };
        }
        LUMEN_TRY( InCommandList.Transition( { Transitions.data(), Transitions.size() } ) );
        SceneBuffers.bNeedsBarrier = false;
    }

    const FRenderCameraRecord *ActiveCamera = InFrame.Snapshot.FindActiveCamera();
    const PathTracing::FPTViewKey ViewKey{
        .bHasActiveCamera      = ActiveCamera != nullptr,
        .View                  = ActiveCamera != nullptr ? ActiveCamera->View : Maths::FMat4x4f::Identity(),
        .Projection            = ActiveCamera != nullptr ? ActiveCamera->Projection : Maths::FMat4x4f::Identity(),
        .EnvironmentGeneration = InEnvironment.Generation,
        .InternalExtent        = InternalExtent,
        .Exposure              = Desc.Exposure,
        .MaxBounces            = Desc.MaxBounces,
        .bAccumulate           = Desc.bAccumulate,
        .SkyOverride           = UniformSkyOverride,
    };
    static_cast<void>( Accumulation.Apply( ViewKey, bSceneChanged, Desc.bAccumulate ) );

    const UInt32 CurrentSamples = Accumulation.GetSampleCount();
    const Bool bShouldTrace     = not Desc.bAccumulate or Desc.TargetSamples == 0U or CurrentSamples < Desc.TargetSamples;

    const Float32 OutputAspect = static_cast<Float32>( InFrame.Extent.Width ) / static_cast<Float32>( InFrame.Extent.Height );
    const PathTracing::FPTEnvironmentParams EnvParams = PathTracing::BuildEnvironmentParams( InEnvironment, UniformSkyOverride );

    const PathTracing::FPTFrameParams FrameParams{
        .Camera = PathTracing::ExtractCameraParams( ActiveCamera, OutputAspect ),
        .Sun    = EnvParams.Sun,
        .Sky    = EnvParams.Sky,
        .Clouds = EnvParams.Clouds,
        .Integrator =
            {
                .SampleIndex          = Accumulation.GetRngSeedCounter(),
                .HistoryCount         = Desc.bAccumulate ? CurrentSamples : 0U,
                .MaxBounces           = Desc.MaxBounces,
                .RussianRouletteDepth = DefaultRussianRouletteDepth,
                .RayEpsilon           = DefaultRayEpsilon,
                .MaxRadiance          = DefaultMaxRadiance,
                .PaddingA             = 0.0F,
                .PaddingB             = 0.0F,
            },
        .Scene = SceneBuffers.Counts,
        .Resolve =
            {
                .InternalExtentX = static_cast<Float32>( InternalExtent.Width ),
                .InternalExtentY = static_cast<Float32>( InternalExtent.Height ),
                .RenderScale     = static_cast<Float32>( InternalExtent.Width ) / static_cast<Float32>( InFrame.Extent.Width ),
                .Exposure        = Desc.Exposure,
            },
    };
    const TSpan<const Byte> FrameBytes{ reinterpret_cast<const Byte *>( &FrameParams ), sizeof( FrameParams ) };

    UInt32 DrawCount        = 0U;
    UInt32 ResolveReadIndex = Accumulation.GetLastWrittenIndex();

    if ( bShouldTrace )
    {
        const UInt32 WriteIndex = Accumulation.GetWriteIndex();
        const UInt32 ReadIndex  = Accumulation.GetReadIndex();

        LUMEN_TRY( TransitionTexture( InCommandList, AccumulationTargets[WriteIndex], RHI::ERHIResourceState::RenderTarget ) );
        LUMEN_TRY( TransitionTexture( InCommandList, AccumulationTargets[ReadIndex], RHI::ERHIResourceState::ShaderResource ) );

        SetRenderingTarget( RenderingDesc, *AccumulationTargets[WriteIndex].View, InternalExtent,
                            RHI::FRHIColorClearValue{ .Color = { 0.0F, 0.0F, 0.0F, 1.0F } } );
        LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
        LUMEN_TRY( InCommandList.SetPipeline( *AccumulatePipeline ) );
        LUMEN_TRY( InCommandList.SetBindingSet( 0U, *SceneBuffers.BindingSet ) );
        LUMEN_TRY( InCommandList.SetBindingSet( 1U, *AccumulationTargets[ReadIndex].SampleBindingSet ) );
        LUMEN_TRY( InCommandList.SetInlineConstants( RHI::ERHIShaderStage::AllGraphics, 0U, FrameBytes ) );
        LUMEN_TRY( InCommandList.Draw( RHI::FRHIDrawArguments{ .VertexCount = 3U } ) );
        LUMEN_TRY( InCommandList.EndRendering() );

        LUMEN_TRY( TransitionTexture( InCommandList, AccumulationTargets[WriteIndex], RHI::ERHIResourceState::ShaderResource ) );

        ResolveReadIndex     = WriteIndex;
        bTracedPendingSample = true;
        ++DrawCount;
    }

    LUMEN_TRY(
        TransitionTexture( InCommandList, AccumulationTargets[ResolveReadIndex], RHI::ERHIResourceState::ShaderResource ) );

    LUMEN_EXPECT( Plan, BarrierCache.GetOrResolve( InFrame.Texture ) );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::BeforePass, InCommandList ) );
    SetRenderingTarget( RenderingDesc, InFrame.View, InFrame.Extent, InFrame.Clear );
    LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
    LUMEN_TRY( InCommandList.SetPipeline( *ResolvePipeline ) );
    LUMEN_TRY( InCommandList.SetBindingSet( 0U, *AccumulationTargets[ResolveReadIndex].SampleBindingSet ) );
    LUMEN_TRY( InCommandList.SetInlineConstants( RHI::ERHIShaderStage::AllGraphics, 0U, FrameBytes ) );
    LUMEN_TRY( InCommandList.Draw( RHI::FRHIDrawArguments{ .VertexCount = 3U } ) );
    LUMEN_TRY( InCommandList.EndRendering() );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::AfterPass, InCommandList ) );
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

Lumen::RHI::FRHIExtent3D Lumen::FRenderPathTracingPass::ComputeInternalExtent ( const RHI::FRHIExtent3D &InOutputExtent,
                                                                                const Float32 InRenderScale ) noexcept
{
    const UInt32 Width  = Maths::Max( 1U, static_cast<UInt32>( static_cast<Float32>( InOutputExtent.Width ) * InRenderScale ) );
    const UInt32 Height = Maths::Max( 1U, static_cast<UInt32>( static_cast<Float32>( InOutputExtent.Height ) * InRenderScale ) );
    return { Width, Height, 1U };
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderPathTracingPass::CreateAccumulationTargets ( RHI::IRHIDevice &InDevice,
                                                           const RHI::FRHIExtent3D &InInternalExtent,
                                                           const TSharedRef<RHI::IRHIBindingLayout> &InTextureLayout,
                                                           const TSharedRef<RHI::IRHISampler> &InSampler,
                                                           TArray<FAccumulationTarget, 2U> &OutTargets ) noexcept
{
    for ( USize Index = 0ULL; Index < 2ULL; ++Index )
    {
        const RHI::FRHITextureDesc TextureDesc{
            .Extent         = InInternalExtent,
            .Format         = RHI::ERHIFormat::RGBA32Float,
            .Usage          = RHI::ERHIResourceUsage::RenderTarget | RHI::ERHIResourceUsage::ShaderResource,
            .InitialState   = RHI::ERHIResourceState::Common,
            .OptimizedClear = RHI::FRHIColorClearValue{},
        };
        LUMEN_EXPECT( Texture, InDevice.CreateTexture( TextureDesc ) );

        RHI::FRHITextureViewDesc ViewDesc;
        ViewDesc.Texture = Texture;
        LUMEN_EXPECT( View, InDevice.CreateTextureView( ViewDesc ) );

        LUMEN_EXPECT( BindingSet, InDevice.CreateBindingSet( InTextureLayout ) );
        const RHI::FRHIBindingWrite Write{
            .Slot     = PathTracing::BindingHistoryTexture,
            .Resource = RHI::FRHICombinedTextureSamplerBinding{ .View = View, .Sampler = InSampler },
        };
        LUMEN_TRY( BindingSet->Write( { &Write, 1ULL } ) );

        OutTargets[Index] = FAccumulationTarget{};
        OutTargets[Index].Texture.Emplace( std::move( Texture ) );
        OutTargets[Index].View.Emplace( std::move( View ) );
        OutTargets[Index].SampleBindingSet.Emplace( std::move( BindingSet ) );
        OutTargets[Index].State = RHI::ERHIResourceState::Common;
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderPathTracingPass::RebuildScene ( RHI::IRHIDevice &InDevice,
                                              RHI::IRHIQueue &InQueue,
                                              const FRenderFrameInput &InFrame,
                                              const FRendererAssets &InAssets ) noexcept
{
    TVector<FSurfaceDesc> Surfaces;
    Surfaces.push_back( FSurfaceDesc{} );
    TVector<TPair<FRenderMaterialId, UInt32>> SurfaceIndices;
    TVector<PathTracing::FPTMeshInstance> Instances;

    for ( const FRenderProxyEntry &Proxy : InAssets.GetEntries() )
    {
        if ( not HasAnyFlags( Proxy.Flags, ERenderMeshFlags::Visible ) )
        {
            continue;
        }
        const TOptional<FRenderTransformRecord> Transform = InFrame.Snapshot.GetTransform( Proxy.TransformIndex );
        if ( not Transform or Transform->ProxyId != Proxy.ProxyId ) [[unlikely]]
        {
            return RendererFailure( ERendererError::GraphFailed, "A visible proxy has no transform in the current snapshot." );
        }
        if ( not HasAnyFlags( Transform->Flags, ERenderTransformFlags::Visible ) )
        {
            continue;
        }

        const FRenderGeometryAsset *Asset = InAssets.FindAsset( Proxy.GeometryId );
        if ( Asset == nullptr or Asset->Positions.empty() or Asset->Indices.empty() ) [[unlikely]]
        {
            if ( not LastMissingGeometry or *LastMissingGeometry != Proxy.GeometryId )
            {
                LastMissingGeometry.Emplace( Proxy.GeometryId );
                LUMEN_LOG_WARNING( LogRenderPathTracingPass,
                                   "Visible proxy references missing or unretained geometry {}: skipped by path tracer.",
                                   ToString( Proxy.GeometryId.GetValue() ) );
            }
            continue;
        }
        if ( LastMissingGeometry and *LastMissingGeometry == Proxy.GeometryId )
        {
            LastMissingGeometry.Reset();
        }

        UInt32 SurfaceIndex                  = 0U;
        const FRenderMaterialAsset *Material = InAssets.FindMaterial( Proxy.MaterialId );
        if ( Material != nullptr and Material->Surface.HasValue() )
        {
            SurfaceIndex = FindOrAppendMaterialSurface( SurfaceIndices, Surfaces, *Material );
            if ( LastFallbackMaterial and *LastFallbackMaterial == Proxy.MaterialId )
            {
                LastFallbackMaterial.Reset();
            }
        }
        else if ( not LastFallbackMaterial or *LastFallbackMaterial != Proxy.MaterialId )
        {
            LastFallbackMaterial.Emplace( Proxy.MaterialId );
            LUMEN_LOG_WARNING( LogRenderPathTracingPass,
                               "Visible proxy material {} has no surface description; default dielectric surface used.",
                               ToString( Proxy.MaterialId.GetValue() ) );
        }

        Instances.push_back( PathTracing::FPTMeshInstance{
            .GeometryId   = Asset->Id,
            .Positions    = { Asset->Positions.data(), Asset->Positions.size() },
            .Normals      = { Asset->Normals.data(), Asset->Normals.size() },
            .Indices      = { Asset->Indices.data(), Asset->Indices.size() },
            .SurfaceIndex = SurfaceIndex,
            .World        = Transform->WorldTransform,
        } );
    }

    const UInt64 ReportedLimit  = InDevice.GetLimits().MaxBufferSize;
    const UInt64 MaxBufferBytes = ReportedLimit > 0ULL ? ReportedLimit : DefaultMaxStorageBufferBytes;
    const UInt64 MaxTrianglesBound =
        Maths::Max( 1ULL, MaxBufferBytes / static_cast<UInt64>( sizeof( PathTracing::FPTPackedTriangle ) ) );
    const UInt32 MaxTriangles = static_cast<UInt32>( Maths::Min( MaxTrianglesBound, static_cast<UInt64>( 1U << 24U ) ) );

    const PathTracing::FPTBuildOptions Options{ .MaxTriangles = MaxTriangles };
    LUMEN_EXPECT( BuiltScene, PathTracing::FPTSceneBuilder{}.Build( { Instances.data(), Instances.size() },
                                                                    { Surfaces.data(), Surfaces.size() }, Options ) );

    return UploadSceneBuffers( InDevice, InQueue, BuiltScene );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderPathTracingPass::UploadSceneBuffers (
    RHI::IRHIDevice &InDevice, RHI::IRHIQueue &InQueue, const PathTracing::FPTScene &InScene ) noexcept
{
    static constexpr Byte DummyZero[MinimumDummyBufferBytes]{};

    const FStorageBufferSpec Specs[6] = {
        { .Slot     = PathTracing::BindingNodes,
          .Data     = InScene.Nodes.data(),
          .ByteSize = static_cast<UInt64>( InScene.Nodes.size() ) * sizeof( PathTracing::FPTBvhNode ),
          .Name     = "Nodes" },
        { .Slot     = PathTracing::BindingTriangles,
          .Data     = InScene.Triangles.data(),
          .ByteSize = static_cast<UInt64>( InScene.Triangles.size() ) * sizeof( PathTracing::FPTPackedTriangle ),
          .Name     = "Triangles" },
        { .Slot     = PathTracing::BindingNormals,
          .Data     = InScene.Normals.data(),
          .ByteSize = static_cast<UInt64>( InScene.Normals.size() ) * sizeof( PathTracing::FPTPackedNormal ),
          .Name     = "Normals" },
        { .Slot     = PathTracing::BindingNormalIndices,
          .Data     = InScene.NormalIndices.data(),
          .ByteSize = static_cast<UInt64>( InScene.NormalIndices.size() ) * sizeof( UInt32 ),
          .Name     = "NormalIndices" },
        { .Slot     = PathTracing::BindingSurfaces,
          .Data     = InScene.Surfaces.data(),
          .ByteSize = static_cast<UInt64>( InScene.Surfaces.size() ) * sizeof( PathTracing::FPTPackedSurface ),
          .Name     = "Surfaces" },
        { .Slot     = PathTracing::BindingEmissives,
          .Data     = InScene.Emissives.data(),
          .ByteSize = static_cast<UInt64>( InScene.Emissives.size() ) * sizeof( PathTracing::FPTPackedEmissive ),
          .Name     = "Emissives" },
    };

    const UInt64 ReportedLimit  = InDevice.GetLimits().MaxBufferSize;
    const UInt64 MaxBufferBytes = ReportedLimit > 0ULL ? ReportedLimit : DefaultMaxStorageBufferBytes;

    UInt64 UploadSizes[6]{};
    UInt64 StagingOffsets[6]{};
    UInt64 TotalStagingBytes = 0ULL;

    for ( USize Index = 0ULL; Index < 6ULL; ++Index )
    {
        const UInt64 UploadBytes = Specs[Index].ByteSize > 0ULL ? Specs[Index].ByteSize : MinimumDummyBufferBytes;
        if ( UploadBytes > MaxBufferBytes ) [[unlikely]]
        {
            FString Message = "Path tracing storage buffer '";
            Message += Specs[Index].Name;
            Message += "' requires ";
            Message += ToString( UploadBytes );
            Message += " bytes, exceeding device limit ";
            Message += ToString( MaxBufferBytes );
            Message += ".";
            return RendererFailure( ERendererError::CapacityExceeded, std::move( Message ) );
        }

        const TOptional<UInt64> NextTotal = RHI::RHICheckedAdd( TotalStagingBytes, UploadBytes );
        if ( not NextTotal or *NextTotal > MaxBufferBytes ) [[unlikely]]
        {
            FString Message = "Path tracing scene staging upload exceeds device buffer limit of ";
            Message += ToString( MaxBufferBytes );
            Message += " bytes.";
            return RendererFailure( ERendererError::CapacityExceeded, std::move( Message ) );
        }

        UploadSizes[Index]    = UploadBytes;
        StagingOffsets[Index] = TotalStagingBytes;
        TotalStagingBytes     = *NextTotal;
    }

    LUMEN_EXPECT( UploadAllocator, InDevice.CreateUploadAllocator( TotalStagingBytes ) );
    LUMEN_EXPECT( Staging, UploadAllocator->Allocate( RHI::FRHIAllocationDesc{
                               .Size        = TotalStagingBytes,
                               .Alignment   = 16ULL,
                               .MemoryClass = RHI::ERHIMemoryClass::Upload,
                           } ) );

    FScopedUploadRange UploadRange( UploadAllocator, std::move( Staging ) );
    const RHI::FRHIUploadAllocation &Allocation = UploadRange.GetAllocation();

    TArray<TOptional<TSharedRef<RHI::IRHIBuffer>>, 6U> NewBuffers{};
    for ( USize Index = 0ULL; Index < 6ULL; ++Index )
    {
        const void *SourceBytes = Specs[Index].ByteSize > 0ULL ? Specs[Index].Data : static_cast<const void *>( DummyZero );
        std::memcpy( Allocation.MappedData.data() + static_cast<USize>( StagingOffsets[Index] ), SourceBytes,
                     static_cast<USize>( UploadSizes[Index] ) );

        const RHI::FRHIBufferDesc BufferDesc{
            .Size         = UploadSizes[Index],
            .Usage        = RHI::ERHIResourceUsage::ShaderResource | RHI::ERHIResourceUsage::CopyDestination,
            .MemoryClass  = RHI::ERHIMemoryClass::DeviceLocal,
            .InitialState = RHI::ERHIResourceState::Common,
        };
        LUMEN_EXPECT( CreatedBuffer, InDevice.CreateBuffer( BufferDesc ) );
        NewBuffers[Index].Emplace( std::move( CreatedBuffer ) );
    }

    LUMEN_EXPECT( CommandAllocator, InDevice.CreateCommandAllocator( InQueue.GetType() ) );
    LUMEN_EXPECT( CommandList, InDevice.CreateCommandList( CommandAllocator ) );
    LUMEN_TRY( CommandList->Begin() );
    for ( USize Index = 0ULL; Index < 6ULL; ++Index )
    {
        LUMEN_TRY( CommandList->CopyBuffer( Allocation.Buffer, *NewBuffers[Index],
                                            RHI::FRHIBufferCopy{ .SourceOffset      = StagingOffsets[Index],
                                                                 .DestinationOffset = 0ULL,
                                                                 .Size              = UploadSizes[Index] } ) );
    }
    LUMEN_TRY( CommandList->End() );

    const UInt64 LastCompleted = InQueue.GetCompletedValue().Value;
    if ( LastCompleted == ~0ULL ) [[unlikely]]
    {
        return RendererFailure( ERendererError::RHIError, "Queue completion timeline saturated during scene upload." );
    }

    RHI::FRHISubmitDesc Submit;
    Submit.CommandLists.push_back( CommandList );
    Submit.Completion = { LastCompleted + 1ULL };
    LUMEN_TRY( InQueue.Submit( Submit ) );
    LUMEN_TRY( InQueue.Wait( Submit.Completion, 1.0 ) );
    LUMEN_TRY( CommandAllocator->Reset( InQueue.GetCompletedValue() ) );
    UploadRange.Free();

    LUMEN_EXPECT( BindingSet, InDevice.CreateBindingSet( *SceneBindingLayout ) );
    TArray<RHI::FRHIBindingWrite, 6U> Writes{};
    for ( USize Index = 0ULL; Index < 6ULL; ++Index )
    {
        Writes[Index] = RHI::FRHIBindingWrite{
            .Slot     = Specs[Index].Slot,
            .Resource = RHI::FRHIBufferBinding{ .Buffer = *NewBuffers[Index], .Offset = 0ULL, .Size = UploadSizes[Index] },
        };
    }
    LUMEN_TRY( BindingSet->Write( { Writes.data(), Writes.size() } ) );

    SceneBuffers.Buffers = std::move( NewBuffers );
    SceneBuffers.BindingSet.Emplace( std::move( BindingSet ) );
    SceneBuffers.Counts = PathTracing::FPTSceneCounts{
        .NodeCount     = static_cast<UInt32>( InScene.Nodes.size() ),
        .TriangleCount = static_cast<UInt32>( InScene.Triangles.size() ),
        .SurfaceCount  = static_cast<UInt32>( InScene.Surfaces.size() ),
        .EmissiveCount = static_cast<UInt32>( InScene.Emissives.size() ),
    };
    SceneBuffers.bNeedsBarrier = true;
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderPathTracingPass::TransitionTexture (
    RHI::IRHICommandList &InCommandList, FAccumulationTarget &InOutTarget, const RHI::ERHIResourceState InAfter ) noexcept
{
    if ( InOutTarget.State == InAfter )
    {
        return {};
    }

    const RHI::FRHITransition Transition = RHI::FRHITextureTransition{
        .Texture          = *InOutTarget.Texture,
        .Range            = RHI::FRHISubresourceRange{},
        .Before           = InOutTarget.State,
        .After            = InAfter,
        .SourceQueue      = RHI::ERHIQueueType::Graphics,
        .DestinationQueue = RHI::ERHIQueueType::Graphics,
    };
    LUMEN_TRY( InCommandList.Transition( { &Transition, 1ULL } ) );
    InOutTarget.State = InAfter;
    return {};
}

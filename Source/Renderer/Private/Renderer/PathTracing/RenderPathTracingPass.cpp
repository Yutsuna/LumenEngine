/**
 * @file RenderPathTracingPass.cpp
 * @brief Implements the private path tracing pass orchestrator.
 */

#include <Renderer/PathTracing/RenderPathTracingPass.hpp>

#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Device/IRHIDevice.hpp>

#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/PathTracing/PathTracingCamera.hpp>
#include <Renderer/PathTracing/PathTracingFrameRecorder.hpp>
#include <Renderer/PathTracing/PathTracingSky.hpp>

#include <utility>

/**
 * Private
 */

namespace
{

constexpr Lumen::UInt32 FullscreenTriangleVertexCount = 3U;

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderPathTracingPass, Lumen::FRendererError>
Lumen::FRenderPathTracingPass::Create ( RHI::IRHIDevice &InDevice,
                                        const FRenderSettings &InSettings,
                                        const FRenderPathTracingShaderSet &InShaders,
                                        const RHI::FRHIExtent3D &InOutputExtent,
                                        const TOptional<Maths::FVec3f> &InInitialSkyOverride ) noexcept
{
    LUMEN_TRY( InSettings.Validate() );
    if ( not InOutputExtent.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Path tracing pass requires a valid output extent." );
    }

    TArray<UInt32, PathTracing::SceneBufferSlotCount> SceneSlots{};
    for ( USize Index = 0ULL; Index < PathTracing::SceneBufferSlotCount; ++Index )
    {
        SceneSlots[Index] =
            Index < InShaders.SceneBufferSlots.size() ? InShaders.SceneBufferSlots[Index] : static_cast<UInt32>( Index );
    }
    const TSpan<const UInt32> SceneSlotView{ SceneSlots.data(), SceneSlots.size() };

    LUMEN_EXPECT( CreatedPipelines, PathTracing::FPTPipelines::Create( InDevice, InShaders, SceneSlotView ) );
    LUMEN_EXPECT( CreatedTargets,
                  PathTracing::FPTAccumulationTargets::Create( InDevice, InOutputExtent, InSettings.Image.RenderScale,
                                                               CreatedPipelines.GetTargetLayout() ) );
    LUMEN_EXPECT( CreatedSceneResources,
                  PathTracing::FPTSceneGpuResources::Create( InDevice, CreatedPipelines.GetSceneLayout(), SceneSlotView ) );

    return FRenderPathTracingPass( InSettings, InInitialSkyOverride, std::move( CreatedPipelines ), std::move( CreatedTargets ),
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

    return ResizeTargets( InDevice, InOutputExtent, Settings.Image.RenderScale );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderPathTracingPass::ApplySettings (
    RHI::IRHIDevice &InDevice, const FRenderSettings &InSettings, const RHI::FRHIExtent3D &InOutputExtent ) noexcept
{
    LUMEN_TRY( InSettings.Validate() );
    LUMEN_TRY( ResizeTargets( InDevice, InOutputExtent, InSettings.Image.RenderScale ) );
    Settings = InSettings;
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
    PendingPlan.Reset();

    LUMEN_TRY( Resize( InDevice, InFrame.Extent ) );
    LUMEN_EXPECT( bSceneChanged, SceneResources.SyncAndUploadIfNeeded( InDevice, InQueue, InFrame, InAssets ) );
    LUMEN_TRY( SceneResources.RecordBarriersIfNeeded( InCommandList ) );

    const PathTracing::FPTFramePlan Plan     = PlanFrame( InFrame, InEnvironment, bSceneChanged );
    const PathTracing::FPTFrameParams Params = BuildFrameParams( InFrame, InEnvironment, Plan );

    PathTracing::FPTFrameRecorder Recorder( InCommandList, Pipelines, Targets, SceneResources.GetBindingSet(), Params,
                                            Settings.PathTracing );
    if ( not bCloudNoiseBaked )
    {
        LUMEN_TRY( Recorder.BakeCloudNoise() );
    }
    LUMEN_TRY( Recorder.TraceFrame( Plan ) );
    LUMEN_TRY( RecordPresent( InCommandList, InFrame, Recorder.GetParams(), Plan.GetShownImageIndex() ) );

    PendingPlan.Emplace( Plan );
    return Recorder.GetDispatchCount() + 1U;
}

/* */

void Lumen::FRenderPathTracingPass::Commit ( FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( PendingPlan )
    {
        Accumulation.Commit( *PendingPlan );
        bCloudNoiseBaked = true;
        PendingPlan.Reset();
    }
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

Lumen::FRenderPathTracingPass::FRenderPathTracingPass ( const FRenderSettings &InSettings,
                                                        const TOptional<Maths::FVec3f> &InInitialSkyOverride,
                                                        PathTracing::FPTPipelines InPipelines,
                                                        PathTracing::FPTAccumulationTargets InTargets,
                                                        PathTracing::FPTSceneGpuResources InSceneResources ) noexcept
    : Settings( InSettings ), UniformSkyOverride( InInitialSkyOverride ), Pipelines( std::move( InPipelines ) ),
      Targets( std::move( InTargets ) ), SceneResources( std::move( InSceneResources ) )
{
    /* */
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderPathTracingPass::ResizeTargets (
    RHI::IRHIDevice &InDevice, const RHI::FRHIExtent3D &InOutputExtent, const Float32 InRenderScale ) noexcept
{
    Bool bResized = false;
    LUMEN_TRY( Targets.Resize( InDevice, InOutputExtent, InRenderScale, bResized ) );
    if ( bResized )
    {
        Accumulation.ForceReset();
    }
    return {};
}

/* */

Lumen::PathTracing::FPTFramePlan Lumen::FRenderPathTracingPass::PlanFrame ( const FRenderFrameInput &InFrame,
                                                                            const FRenderEnvironment &InEnvironment,
                                                                            const Bool bInSceneChanged ) noexcept
{
    const FRenderCameraRecord *ActiveCamera = InFrame.Snapshot.FindActiveCamera();
    const PathTracing::FPTViewKey ViewKey{
        .bHasActiveCamera      = ActiveCamera != nullptr,
        .View                  = ActiveCamera != nullptr ? ActiveCamera->View : Maths::FMat4x4f::Identity(),
        .Projection            = ActiveCamera != nullptr ? ActiveCamera->Projection : Maths::FMat4x4f::Identity(),
        .EnvironmentGeneration = InEnvironment.Generation,
        .InternalExtent        = Targets.GetInternalExtent(),
        .Settings              = Settings.PathTracing,
        .SkyOverride           = UniformSkyOverride,
    };
    const Float32 OutputAspect = static_cast<Float32>( InFrame.Extent.Width ) / static_cast<Float32>( InFrame.Extent.Height );
    const PathTracing::FPTCameraParams Camera = PathTracing::ExtractCameraParams( ActiveCamera, OutputAspect );
    return Accumulation.Plan( ViewKey, Camera, bInSceneChanged );
}

/* */

Lumen::PathTracing::FPTFrameParams
Lumen::FRenderPathTracingPass::BuildFrameParams ( const FRenderFrameInput &InFrame,
                                                  const FRenderEnvironment &InEnvironment,
                                                  const PathTracing::FPTFramePlan &InPlan ) const noexcept
{
    const PathTracing::FPTEnvironmentParams EnvParams = PathTracing::BuildEnvironmentParams( InEnvironment, UniformSkyOverride );
    const RHI::FRHIExtent3D &InternalExtent           = Targets.GetInternalExtent();
    const PathTracing::FPTSceneCounts &Counts         = SceneResources.GetCounts();
    const FPathTracingDesc &Integrator                = Settings.PathTracing;
    const Float32 Exposure =
        Settings.Image.Exposure * ( Settings.Image.bAutoExposure ? PathTracing::EstimateEnvironmentExposure( EnvParams ) : 1.0F );

    return PathTracing::FPTFrameParams{
        .Camera = InPlan.Camera,
        .History =
            {
                .PreviousPosition = InPlan.PreviousCamera.Position,
                .HistoryCount     = InPlan.HistoryCount,
                .PreviousForward  = InPlan.PreviousCamera.Forward,
                .Flags            = InPlan.HistoryFlags,
                .PreviousRight    = InPlan.PreviousCamera.Right,
                .PaddingRight     = 0.0F,
            },
        .Sun    = EnvParams.Sun,
        .Sky    = EnvParams.Sky,
        .Clouds = EnvParams.Clouds,
        .Integrator =
            {
                .SampleIndex          = InPlan.SampleIndex,
                .MaxBounces           = Integrator.MaxBounces,
                .RussianRouletteDepth = Integrator.RussianRouletteDepth,
                .NodeCount            = Counts.NodeCount,
                .EmissiveCount        = Counts.EmissiveCount,
                .RayEpsilon           = Integrator.RayEpsilon,
                .MaxRadiance          = Integrator.MaxRadiance,
                .EmissivePower        = Counts.EmissivePower,
            },
        .Resolve =
            {
                .InternalExtentX = static_cast<Float32>( InternalExtent.Width ),
                .InternalExtentY = static_cast<Float32>( InternalExtent.Height ),
                .RenderScale     = static_cast<Float32>( InternalExtent.Width ) / static_cast<Float32>( InFrame.Extent.Width ),
                .Exposure        = Exposure,
            },
        .Denoise = { .LuminanceSigma = Integrator.Denoise.LuminanceSigma },
        .Slots   = InPlan.Slots,
        .Sampling =
            {
                .SunShare        = Integrator.Light.SunShare,
                .LightCandidates = Integrator.Light.Candidates,
                .Regularization  = Integrator.Regularization,
            },
    };
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderPathTracingPass::RecordPresent ( RHI::IRHICommandList &InCommandList,
                                               const FRenderFrameInput &InFrame,
                                               const PathTracing::FPTFrameParams &InFrameParams,
                                               const UInt32 InImageIndex ) noexcept
{
    using PathTracing::EPTBindingSet;
    using PathTracing::EPTTarget;

    const EPTTarget Sampled[] = { PathTracing::SelectOfPair( EPTTarget::Lighting0, InImageIndex ), EPTTarget::Albedo };
    LUMEN_TRY( Targets.PrepareFor( InCommandList, Sampled, {} ) );

    LUMEN_EXPECT( Plan, BarrierCache.GetOrResolve( InFrame.Texture ) );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::BeforePass, InCommandList ) );
    RenderingDesc.ColorAttachments.resize( 1ULL );
    SetRenderingTarget( RenderingDesc, InFrame.View, InFrame.Extent, InFrame.Clear );
    LUMEN_TRY( InCommandList.BeginRendering( RenderingDesc ) );
    LUMEN_TRY( InCommandList.SetPipeline( Pipelines.GetPresent() ) );
    LUMEN_TRY( InCommandList.SetBindingSet( PathTracing::TargetBindingSetIndex, Targets.GetBindingSet( PathTracing::SelectOfPair(
                                                                                    EPTBindingSet::Trace0, InImageIndex ) ) ) );
    LUMEN_TRY( InCommandList.SetInlineConstants(
        PathTracing::FrameParamStages, 0U, { reinterpret_cast<const Byte *>( &InFrameParams ), sizeof( InFrameParams ) } ) );
    LUMEN_TRY( InCommandList.Draw( RHI::FRHIDrawArguments{ .VertexCount = FullscreenTriangleVertexCount } ) );
    LUMEN_TRY( InCommandList.EndRendering() );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::AfterPass, InCommandList ) );
    return {};
}

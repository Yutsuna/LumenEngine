/**
 * @file RenderPathTracingPass.hpp
 * @brief Private path tracing pass orchestrator: trace with reprojected history, denoiser and tonemapped resolve.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Vec.hpp>
#include <Memory/Span.hpp>
#include <RHI/Bindings/IRHIBindingLayout.hpp>
#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <RHI/Pipelines/IRHIPipeline.hpp>
#include <RHI/Pipelines/IRHIPipelineLayout.hpp>
#include <RHI/Resources/IRHISampler.hpp>
#include <RHI/Shaders/IRHIShader.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <Renderer/Execution/RenderBarrierCache.hpp>
#include <Renderer/Execution/RenderFrameInput.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>
#include <Renderer/PathTracing/PathTracingTargets.hpp>
#include <Renderer/PathTracing/Scene/PathTracingSceneResources.hpp>
#include <Renderer/PathTracing/TemporalAccumulation.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

class FRendererAssets;

namespace RHI
{

    class IRHIDevice;
    class IRHICommandList;
    class IRHIQueue;

} // namespace RHI

/**
 * @class FRenderPathTracingPass
 * @brief Orchestrates unidirectional path tracing, temporal accumulation, the wavelet denoiser and the
 *        ACES/sRGB resolve.
 * @details Each traced frame draws the trace stage once (radiance history, surface and albedo targets), then,
 *          when denoising, DenoiseWaveletPassCount post-stage passes, then the resolve into the frame target.
 *          A converged frame that traces nothing resolves the last filtered result again.
 */
class FRenderPathTracingPass final
{
public:

    /** @brief Validates precompiled path tracing stages and creates GPU pipelines, targets and scene buffers. */
    [[nodiscard]] static TExpected<FRenderPathTracingPass, FRendererError>
    Create ( RHI::IRHIDevice &InDevice,
             const FPathTracingDesc &InDesc,
             const FRenderPathTracingShaderSet &InShaders,
             const RHI::FRHIExtent3D &InOutputExtent,
             const TOptional<Maths::FVec3f> &InInitialSkyOverride = {} ) noexcept;

    FRenderPathTracingPass ( const FRenderPathTracingPass & )           = delete;
    FRenderPathTracingPass &operator=( const FRenderPathTracingPass & ) = delete;
    FRenderPathTracingPass ( FRenderPathTracingPass && )                = default;
    FRenderPathTracingPass &operator=( FRenderPathTracingPass && )      = default;
    ~FRenderPathTracingPass ()                                          = default;

public:

    [[nodiscard]] TExpected<void, FRendererError> Resize ( RHI::IRHIDevice &InDevice,
                                                           const RHI::FRHIExtent3D &InOutputExtent ) noexcept;

    [[nodiscard]] TExpected<UInt32, FRendererError> Record ( RHI::IRHICommandList &InCommandList,
                                                             RHI::IRHIDevice &InDevice,
                                                             RHI::IRHIQueue &InQueue,
                                                             const FRenderFrameInput &InFrame,
                                                             const FRendererAssets &InAssets,
                                                             const FRenderEnvironment &InEnvironment ) noexcept;

    void Commit ( FRenderFrameStatus &InOutStatus ) noexcept;
    void SetUniformSkyOverrideForTest ( const TOptional<Maths::FVec3f> &InRadiance ) noexcept;
    [[nodiscard]] UInt32 GetSampleCount () const noexcept;

private:

    struct FPipelineState final
    {
        TSharedRef<RHI::IRHIShader> FullscreenVertexShader;
        TSharedRef<RHI::IRHIShader> AccumulatePixelShader;
        TSharedRef<RHI::IRHIShader> ResolvePixelShader;
        TSharedRef<RHI::IRHIBindingLayout> SceneBindingLayout;
        TSharedRef<RHI::IRHIBindingLayout> HistoryBindingLayout;
        TSharedRef<RHI::IRHIBindingLayout> PostBindingLayout;
        TSharedRef<RHI::IRHISampler> NearestSampler;
        TSharedRef<RHI::IRHIPipelineLayout> AccumulatePipelineLayout;
        TSharedRef<RHI::IRHIPipelineLayout> PostPipelineLayout;
        TSharedRef<RHI::IRHIPipeline> AccumulatePipeline;
        TSharedRef<RHI::IRHIPipeline> FilterPipeline;
        TSharedRef<RHI::IRHIPipeline> ResolvePipeline;
    };

    FRenderPathTracingPass ( const FPathTracingDesc &InDesc,
                             const TOptional<Maths::FVec3f> &InInitialSkyOverride,
                             FPipelineState InPipelines,
                             PathTracing::FPTAccumulationTargets InTargets,
                             PathTracing::FPTSceneGpuResources InSceneResources ) noexcept;

    [[nodiscard]] static TExpected<FPipelineState, FRendererError> CreatePipelines ( RHI::IRHIDevice &InDevice,
                                                                                     const FRenderPathTracingShaderSet &InShaders,
                                                                                     TSpan<const UInt32> InSceneSlots ) noexcept;

    [[nodiscard]] PathTracing::FPTFrameParams BuildFrameParams ( const FRenderFrameInput &InFrame,
                                                                 const FRenderEnvironment &InEnvironment,
                                                                 const PathTracing::FPTCameraParams &InCamera,
                                                                 UInt32 InCurrentSamples ) const noexcept;

    [[nodiscard]] TExpected<void, FRendererError> RecordAccumulatePass ( RHI::IRHICommandList &InCommandList,
                                                                         const PathTracing::FPTFrameParams &InFrameParams,
                                                                         UInt32 InWriteIndex,
                                                                         UInt32 InReadIndex ) noexcept;

    /** @brief Draws the wavelet passes over the history written at InHistoryIndex; returns the draw count. */
    [[nodiscard]] TExpected<UInt32, FRendererError> RecordWaveletPasses ( RHI::IRHICommandList &InCommandList,
                                                                          const PathTracing::FPTFrameParams &InFrameParams,
                                                                          UInt32 InHistoryIndex ) noexcept;

    [[nodiscard]] TExpected<void, FRendererError> RecordResolvePass ( RHI::IRHICommandList &InCommandList,
                                                                      const FRenderFrameInput &InFrame,
                                                                      const PathTracing::FPTFrameParams &InFrameParams,
                                                                      UInt32 InHistoryIndex ) noexcept;

private:

    FPathTracingDesc Desc{};
    TOptional<Maths::FVec3f> UniformSkyOverride;

    FPipelineState Pipelines;
    PathTracing::FPTAccumulationTargets Targets;
    PathTracing::FPTSceneGpuResources SceneResources;
    PathTracing::FTemporalAccumulationState Accumulation;
    Bool bTracedPendingSample = false;

    /** Camera of the frame being recorded, and of the frame whose result the history holds. */
    PathTracing::FPTCameraParams PendingCamera{};
    TOptional<PathTracing::FPTCameraParams> HistoryCamera;
    /** Filter target holding the last denoised result, valid once a denoised frame was committed. */
    UInt32 LastFilterIndex  = 0U;
    Bool bHasFilteredResult = false;
    Bool bFilteredPending   = false;

    FRenderBarrierCache BarrierCache;
    RHI::FRHIRenderingDesc RenderingDesc{};
};

} // namespace Lumen

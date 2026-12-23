/**
 * @file RenderPathTracingPass.hpp
 * @brief Private path tracing pass orchestrator: accumulation, compute kernels and tonemapped present.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Vec.hpp>
#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <Renderer/Execution/RenderBarrierCache.hpp>
#include <Renderer/Execution/RenderFrameInput.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>
#include <Renderer/PathTracing/PathTracingPipelines.hpp>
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
 *        ACES/sRGB present.
 * @details The image is split in four slots, one pixel of every 2x2 block each, and a frame traces one of them: the
 *          image shown is at full resolution and follows the camera every frame, while the bounced light of a pixel is
 *          refreshed every fourth one. The first frame, and any frame without a usable history, traces all four. A
 *          frame that has nothing left to trace only shows the last image again.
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

    /** @brief Records one frame and returns the draws and dispatches it issues. */
    [[nodiscard]] TExpected<UInt32, FRendererError> Record ( RHI::IRHICommandList &InCommandList,
                                                             RHI::IRHIDevice &InDevice,
                                                             RHI::IRHIQueue &InQueue,
                                                             const FRenderFrameInput &InFrame,
                                                             const FRendererAssets &InAssets,
                                                             const FRenderEnvironment &InEnvironment ) noexcept;

    /** @brief Keeps what the recorded frame accumulated: call it once the frame is submitted. */
    void Commit ( FRenderFrameStatus &InOutStatus ) noexcept;
    void SetUniformSkyOverrideForTest ( const TOptional<Maths::FVec3f> &InRadiance ) noexcept;
    [[nodiscard]] UInt32 GetSampleCount () const noexcept;

private:

    FRenderPathTracingPass ( const FPathTracingDesc &InDesc,
                             const TOptional<Maths::FVec3f> &InInitialSkyOverride,
                             PathTracing::FPTPipelines InPipelines,
                             PathTracing::FPTAccumulationTargets InTargets,
                             PathTracing::FPTSceneGpuResources InSceneResources ) noexcept;

    [[nodiscard]] PathTracing::FPTFramePlan
    PlanFrame ( const FRenderFrameInput &InFrame, const FRenderEnvironment &InEnvironment, Bool bInSceneChanged ) noexcept;

    [[nodiscard]] PathTracing::FPTFrameParams BuildFrameParams ( const FRenderFrameInput &InFrame,
                                                                 const FRenderEnvironment &InEnvironment,
                                                                 const PathTracing::FPTFramePlan &InPlan ) const noexcept;

    /** @brief Draws the image of InImageIndex, tone mapped, into the frame target. */
    [[nodiscard]] TExpected<void, FRendererError> RecordPresent ( RHI::IRHICommandList &InCommandList,
                                                                  const FRenderFrameInput &InFrame,
                                                                  const PathTracing::FPTFrameParams &InFrameParams,
                                                                  UInt32 InImageIndex ) noexcept;

private:

    FPathTracingDesc Desc{};
    TOptional<Maths::FVec3f> UniformSkyOverride;

    PathTracing::FPTPipelines Pipelines;
    PathTracing::FPTAccumulationTargets Targets;
    PathTracing::FPTSceneGpuResources SceneResources;
    PathTracing::FTemporalAccumulationState Accumulation;

    /** Plan of the frame recorded and not committed yet. */
    TOptional<PathTracing::FPTFramePlan> PendingPlan;
    Bool bCloudNoiseBaked = false;

    FRenderBarrierCache BarrierCache;
    RHI::FRHIRenderingDesc RenderingDesc{};
};

} // namespace Lumen

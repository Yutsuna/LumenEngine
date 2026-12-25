/**
 * @file RenderFrameLoop.hpp
 * @brief Per-frame orchestration; the only writer of FRenderFrameStatus.
 */

#pragma once

#include <Maths/Vec.hpp>
#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <Renderer/Backend/RenderFeatureHost.hpp>
#include <Renderer/Execution/RenderFeature.hpp>
#include <Renderer/Execution/RenderFrameInput.hpp>
#include <Renderer/Execution/RenderFrameResources.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Execution/RenderPostFeatureChain.hpp>
#include <Renderer/Execution/RenderSettings.hpp>
#include <Renderer/Execution/RendererAssets.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

class FRenderSnapshotStream;

namespace RHI
{
    class IRHIDevice;
}

/**
 * @class FRenderFrameLoop
 * @brief Unrolls one frame: wait, consume, acquire, record, submit, commit.
 * @details Components return TExpected; this class maps failures to frame results in one place.
 */
class FRenderFrameLoop final
{
public:

    FRenderFrameLoop ( FRenderFrameResources &InResources,
                       FRendererAssets &InAssets,
                       FRenderFeatureHost &InHost,
                       TSharedPtr<IRenderFeature> InFeature,
                       FRenderSnapshotStream &InStream,
                       RHI::IRHIDevice &InDevice,
                       const FRenderEnvironment &InEnvironment,
                       const FRenderPathTracingShaderSet &InPathTracingShaders,
                       const FRenderSettings &InSettings,
                       UInt64 InVideoMemoryTotalBytes ) noexcept;

    FRenderFrameLoop ( const FRenderFrameLoop & )           = delete;
    FRenderFrameLoop &operator=( const FRenderFrameLoop & ) = delete;

public:

    void Render ( const FRenderFrameRequest &InFrame, FRenderFrameStatus &InOutStatus ) noexcept;
    void Resize ( const FRenderExtent3D &InExtent, FRenderFrameStatus &InOutStatus ) noexcept;
    void Shutdown ( FRenderFrameStatus &InOutStatus ) noexcept;

    /**
     * @brief Waits a short time for what holds back the waiting frame, or else for the frame in flight to map its readback.
     * @return True while that work still runs; false once it is over, or when nothing waits for it.
     */
    [[nodiscard]] Bool AwaitInFlightFrame ( FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Returns (and clears) the newest frame that was asked for while the previous one was still running. */
    [[nodiscard]] TOptional<FRenderFrameRequest> TakeWaitingFrame () noexcept;

    /**
     * @brief Switches the technique in effect: completes the in-flight frame, then swaps the passes.
     * @details Render thread only. A path tracing switch builds the new pass first, from the settings in effect, so a
     *          failure leaves the previous technique untouched; the technique already in effect is a no-op. The scene
     *          needs no explicit rebuild: a fresh pass has no history and flattens the retained CPU geometry on its
     *          first frame.
     */
    [[nodiscard]] TExpected<void, FRendererError> SwitchTechnique ( ERenderTechnique InTechnique,
                                                                    FRenderFrameStatus &InOutStatus ) noexcept;

    /**
     * @brief Replaces the settings in effect, from the next frame on.
     * @details Render thread only. Only a new render scale recreates targets, once the in-flight frame completed; a
     *          failure leaves the previous settings and targets untouched. The settings outlive the passes: a technique
     *          switched to later starts from them.
     */
    [[nodiscard]] TExpected<void, FRendererError> ApplySettings ( const FRenderSettings &InSettings,
                                                                  FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Settings in effect. Render thread only. */
    [[nodiscard]] const FRenderSettings &GetSettings () const noexcept;

    /**
     * @brief Initializes and appends a post feature after the in-flight frame completed. Render thread only.
     * @details A duplicate name or an Initialize failure leaves the chain unchanged and is returned.
     */
    [[nodiscard]] TExpected<void, FRendererError> AddPostFeature ( FRenderPostFeature InFeature,
                                                                   FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Drops the post feature named InName after the in-flight frame completed; unknown names are ignored. */
    void RemovePostFeature ( FStringView InName, FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Technique in effect: path tracing exactly while its pass exists. Render thread only. */
    [[nodiscard]] ERenderTechnique GetTechnique () const noexcept;

    /** @brief Evicts forward-pass pipelines no registered material references. Render thread only. */
    void EvictUnusedPipelines () noexcept;

    /** @brief Cached forward-pass pipeline count, or zero when no forward pass exists. */
    [[nodiscard]] USize GetPipelineCacheSize () const noexcept;

    /** @brief Arms or clears the test-only uniform sky override on the raster and path tracing passes. */
    void SetSkyOverrideForTest ( const TOptional<Maths::FVec3f> &InRadiance ) noexcept;

    /** @brief Returns (and clears) the diagnostic captured by the last failed phase, if any. Render-thread only. */
    [[nodiscard]] TOptional<FRendererError> TakeLastError () noexcept;

private:

    /** @brief Maps a component failure to the single observable frame result. */
    [[nodiscard]] static ERenderFrameResult ToFrameResult ( ERendererError InError ) noexcept;

    /** @brief Ends the frame on InError: maps it to the frame result and keeps the diagnostic for the error channel. */
    void Fail ( FRendererError InError, FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Fails the frame when InResult holds an error; returns whether it holds none. */
    [[nodiscard]] Bool Check ( TExpected<void, FRendererError> InResult, FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Same as Check, for what the next successful frame would hide: the error is also logged with its operation. */
    [[nodiscard]] Bool
    CheckLogged ( TExpected<void, FRendererError> InResult, FStringView InOperation, FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Resizes the main feature, which must exist, with its error converted. */
    [[nodiscard]] TExpected<void, FRendererError> ResizeFeature ( const FRenderExtent3D &InExtent ) noexcept;

    /**
     * @brief Timeline value the next frame has to wait for before it is recorded.
     * @details A path traced or raster session on the screen lets the GPU keep one frame ahead: what these passes draw
     *          from is written by the command stream alone. Everything else (forward pass alone, features, readback) may
     *          write from the CPU what the previous frame still reads, and waits for that frame.
     */
    [[nodiscard]] UInt64 GetBlockingValue () const noexcept;

    /** @brief Checks without blocking that the next frame can be recorded; false when it has to wait, or fails. */
    [[nodiscard]] Bool WaitForPreviousFrame ( const FRenderFrameRequest &InFrame, FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Swaps and consumes the latest snapshot into OutView; false when nothing was published yet. */
    [[nodiscard]] Bool ConsumeSnapshot ( const FRenderFrameRequest &InFrame,
                                         FRenderFrameStatus &InOutStatus,
                                         FRenderSnapshotView &OutView ) noexcept;

    /** @brief Creates the forward pass from the first live material when no default shaders were supplied. */
    [[nodiscard]] TExpected<void, FRendererError> EnsureForwardPass () noexcept;

    /** @brief Syncs proxies from the snapshot for the active pass; fails on capacity overflow. */
    [[nodiscard]] TExpected<void, FRendererError> SyncProxies ( const FRenderSnapshotView &InView,
                                                                FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Acquires the presenter image when presenting; a suboptimal swapchain still continues the frame. */
    [[nodiscard]] Bool AcquirePresenterImage ( FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Resolves the frame input: acquired image when presenting, offscreen target otherwise. */
    [[nodiscard]] FRenderFrameInput MakeFrameInput ( const FRenderSnapshotView &InView ) noexcept;

    [[nodiscard]] Bool CompletePrevious ( FRenderFrameStatus &InOutStatus ) noexcept;

    /**
     * @brief Longest time AwaitInFlightFrame blocks. The end of the frame ends the wait: this only bounds how long a
     *        command that arrives meanwhile is left waiting.
     */
    static constexpr Float32 IdleWaitSeconds = 0.01F;
    /**
     * @brief Longest time Shutdown waits for the last frame, whose readback is lost past it. A driver that compiles its
     *        shaders on their first use can hold that frame back for seconds.
     */
    static constexpr Float32 ShutdownWaitSeconds = 5.0F;

    /** @brief Wait budget of a resize for the in-flight frame. */
    static constexpr Float32 InFlightWaitSeconds = 1.0F;

    /**
     * @brief Wait budget of a change of technique or settings: the first path tracing frame can spend seconds in the
     *        driver compiling its programs, and aborting the change for that would fail a perfectly good request.
     */
    static constexpr Float32 RequestedChangeWaitSeconds = 15.0F;

    /**
     * @brief Blocks (bounded) until the last submission finished, then presents/maps it like the next frame would.
     * @details Required before any change that releases or resizes GPU objects the in-flight frame may use.
     *          A no-op when nothing was submitted; on failure the diagnostic is captured and false returned.
     */
    [[nodiscard]] Bool CompleteInFlightFrame ( FRenderFrameStatus &InOutStatus,
                                               Float32 InTimeoutSeconds = InFlightWaitSeconds ) noexcept;

    /** @brief Records the whole frame into the open command list: content or features, then the readback. */
    [[nodiscard]] TExpected<void, FRendererError> RecordFrame ( const FRenderFrameInput &InFrame,
                                                                FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Anti-aliasing this frame applies: the requested method where the content can take it, else None. */
    [[nodiscard]] EAntiAliasingMethod GetActiveAntiAliasing () const noexcept;

    /** @brief Records the default content, through the FXAA pass when it is active. */
    [[nodiscard]] TExpected<void, FRendererError> RecordContent ( const FRenderFrameInput &InFrame,
                                                                  FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Records the technique in effect into InFrame, or a clear when no pass exists. */
    [[nodiscard]] TExpected<void, FRendererError> RecordDefault ( const FRenderFrameInput &InFrame,
                                                                  FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Records the main feature when there is one, then the post features over the image. */
    [[nodiscard]] TExpected<void, FRendererError> RecordFeatures ( const FRenderFrameInput &InFrame,
                                                                   FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Submits the recorded frame and commits what the passes and features kept for it. */
    [[nodiscard]] TExpected<void, FRendererError> SubmitFrame ( FRenderFrameStatus &InOutStatus ) noexcept;

private:

    void PresentAcquired ( FRenderFrameStatus &InOutStatus ) noexcept;
    void MapReadback ( FRenderFrameStatus &InOutStatus ) noexcept;

private:

    FRenderFrameResources &Resources;
    FRendererAssets &Assets;
    FRenderFeatureHost &Host;
    TSharedPtr<IRenderFeature> Feature;
    FRenderPostFeatureChain PostFeatures;
    FRenderSnapshotStream &Stream;
    RHI::IRHIDevice &Device;
    const FRenderEnvironment &Environment;
    const FRenderPathTracingShaderSet &PathTracingShaders;
    FRenderSettings Settings;
    /** @brief Memory of the adapter, 0 when unknown. */
    UInt64 VideoMemoryTotalBytes = 0ULL;

    /** @brief Reused clear-only rendering description when no pass exists. */
    RHI::FRHIRenderingDesc ClearDesc{};

    /** @brief True from a submission the GPU did not finish at once until its end was seen. */
    Bool bFrameInFlight = false;
    /** @brief Newest frame asked for while the GPU was busy; rendered as soon as it is free. */
    TOptional<FRenderFrameRequest> WaitingFrame;
    /** @brief When the last image was handed to the screen. */
    TOptional<Float64> LastPresentSeconds;

    /** @brief Diagnostic of the last failed phase; the status enum alone cannot carry it. */
    TOptional<FRendererError> LastError;
};

} // namespace Lumen

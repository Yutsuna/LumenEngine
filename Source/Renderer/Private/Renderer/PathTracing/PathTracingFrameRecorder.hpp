/**
 * @file PathTracingFrameRecorder.hpp
 * @brief Records the kernels of one path traced frame.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Memory/Span.hpp>
#include <RHI/Bindings/IRHIBindingSet.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Execution/RenderSettings.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>
#include <Renderer/PathTracing/PathTracingPipelines.hpp>
#include <Renderer/PathTracing/PathTracingTargets.hpp>
#include <Renderer/PathTracing/TemporalAccumulation.hpp>
#include <Templates/Expected.hpp>

namespace Lumen
{

namespace RHI
{

    class IRHICommandList;

} // namespace RHI

namespace PathTracing
{

    /**
     * @class FPTFrameRecorder
     * @brief Turns a frame plan into dispatches.
     * @details Borrows everything it is given for the length of one Record call. Each dispatch is preceded by the barrier
     *          of what it reads and writes, and by the part of the frame parameters that changed since the last one.
     */
    class FPTFrameRecorder final
    {
    public:

        FPTFrameRecorder ( RHI::IRHICommandList &InCommandList,
                           const FPTPipelines &InPipelines,
                           FPTAccumulationTargets &InTargets,
                           const TSharedRef<RHI::IRHIBindingSet> &InSceneBindingSet,
                           const FPTFrameParams &InParams,
                           const FPathTracingDesc &InSettings ) noexcept;

        FPTFrameRecorder ( const FPTFrameRecorder & )           = delete;
        FPTFrameRecorder &operator=( const FPTFrameRecorder & ) = delete;

        /** @brief Bakes the cloud noise every later frame samples. */
        [[nodiscard]] TExpected<void, FRendererError> BakeCloudNoise () noexcept;

        /** @brief Traces what the plan asks for, denoises it and brings the image shown up to date. */
        [[nodiscard]] TExpected<void, FRendererError> TraceFrame ( const FPTFramePlan &InPlan ) noexcept;

        /** @brief Parameters of the last stage recorded: those the image is displayed with. */
        [[nodiscard]] const FPTFrameParams &GetParams () const noexcept;

        /** @brief Dispatches recorded so far. */
        [[nodiscard]] UInt32 GetDispatchCount () const noexcept;

    private:

        /** @brief Adds a sample to the traced slots, inside the image already shown. */
        [[nodiscard]] TExpected<void, FRendererError> TraceSettledFrame ( const FPTFramePlan &InPlan ) noexcept;

        /** @brief Traces a Moving or Full frame: the traced slots follow the camera, and a new image is made. */
        [[nodiscard]] TExpected<void, FRendererError> TraceNewImage ( const FPTFramePlan &InPlan ) noexcept;

        /** @brief Runs a stage for each slot the plan traces, selected in turn; stops at the first failure. */
        template <typename TStage>
        [[nodiscard]] TExpected<void, FRendererError> ForEachSlot ( const FPTFramePlan &InPlan, TStage &&InStage ) noexcept;

        /** @brief Carries the history of the current slot to the camera of the frame. */
        [[nodiscard]] TExpected<void, FRendererError>
        Reproject ( UInt32 InImageIndex, EPTBindingSet InSet, EPTTarget InOutput ) noexcept;

        [[nodiscard]] TExpected<void, FRendererError> Trace ( EPTBindingSet InSet, EPTTarget InOutput ) noexcept;

        /** @brief First denoising pass: over neighbouring pixels, whatever their slot. */
        [[nodiscard]] TExpected<void, FRendererError> FilterFine () noexcept;

        /**
         * @brief Wider passes over the pixels of the current slot, into an image.
         * @param bInUnfiltered Whether they start from unfiltered lighting rather than from the result of FilterFine.
         */
        [[nodiscard]] TExpected<void, FRendererError> FilterCoarse ( UInt32 InImageIndex, Bool bInUnfiltered ) noexcept;

        /** @brief Fills the pixels of the new image that were not traced. */
        [[nodiscard]] TExpected<void, FRendererError> Compose ( UInt32 InImageIndex ) noexcept;

        void SelectSlot ( UInt32 InSlot ) noexcept;

        /** @brief Dispatches a kernel over InExtent pixels, in square blocks of InBlockSide pixels. */
        [[nodiscard]] TExpected<void, FRendererError> Dispatch ( EPathTracingKernel InKernel,
                                                                 EPTBindingSet InSet,
                                                                 const RHI::FRHIExtent3D &InExtent,
                                                                 UInt32 InBlockSide ) noexcept;

        /** @brief Writes the parameters that changed since the last dispatch; needs a bound pipeline. */
        [[nodiscard]] TExpected<void, FRendererError> UploadParams () noexcept;

    private:

        RHI::IRHICommandList &CommandList;
        const FPTPipelines &Pipelines;
        FPTAccumulationTargets &Targets;
        const TSharedRef<RHI::IRHIBindingSet> &SceneBindingSet;
        FPTFrameParams Params;
        UInt32 CoarsePassCount  = 0U; /**< Even, and 0 without the denoiser. */
        Bool bFrameParamsStale  = true;
        Bool bSlotParamsStale   = false;
        Bool bFilterParamsStale = false;
        UInt32 DispatchCount    = 0U;
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingFrameRecorder.inl"

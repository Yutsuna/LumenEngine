/**
 * @file TemporalAccumulation.hpp
 * @brief Decides what each frame traces and what it keeps of the past: slot rotation, history budget, sample count.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Matrix.hpp>
#include <Maths/Vec.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <Renderer/Execution/RenderSettings.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>
#include <Templates/Array.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace PathTracing
{

    /** @brief Whether paths traced under both settings can be averaged together: same light, gathered the same way. */
    [[nodiscard]] Bool HasSameIntegrator ( const FPathTracingDesc &InSettingsA, const FPathTracingDesc &InSettingsB ) noexcept;

    /**
     * @struct FPTViewKey
     * @brief View, environment and settings deciding how much accumulated history stays reusable.
     * @details Projection, extent, integrator settings and sky override describe a different image: any change
     *          discards the history. The view and the environment generation only move the camera or the light: the
     *          history is reprojected or faded instead (see Plan). The other settings change neither.
     */
    struct FPTViewKey final
    {
        Bool bHasActiveCamera        = false;
        Maths::FMat4x4f View         = Maths::FMat4x4f::Identity();
        Maths::FMat4x4f Projection   = Maths::FMat4x4f::Identity();
        UInt64 EnvironmentGeneration = 0ULL;
        RHI::FRHIExtent3D InternalExtent{};
        FPathTracingDesc Settings{};
        TOptional<Maths::FVec3f> SkyOverride{};

        /** @brief Whether the history of InOther can be reused at all under this key. */
        [[nodiscard]] Bool IsHistoryCompatible ( const FPTViewKey &InOther ) const noexcept;
        [[nodiscard]] Bool HasSameView ( const FPTViewKey &InOther ) const noexcept;
    };

    /**
     * @enum EPTFrameMode
     * @brief How much work a frame does.
     */
    enum class EPTFrameMode : UInt8
    {
        Idle = 0U, /**< Every pixel holds its target: the last image is shown again. */
        Settled,   /**< Nothing moved since every slot was traced: one more sample for the pixels of the traced slots. */
        Moving,    /**< The camera or the light moved: those slots are reprojected and traced, the image follows. */
        Full,      /**< There is no history to reuse: every slot is traced. */
    };

    /**
     * @struct FPTFramePlan
     * @brief What one frame traces, and what it may reuse.
     */
    struct FPTFramePlan final
    {
        EPTFrameMode Mode   = EPTFrameMode::Full;
        Bool bEverySlot     = true; /**< Traces the four slots; otherwise Slot alone. */
        UInt32 Slot         = 0U;
        UInt32 SampleIndex  = 0U; /**< Decorrelates the random stream from frame to frame. */
        UInt32 HistoryCount = 0U; /**< Most samples a reprojected pixel keeps. */
        UInt32 HistoryFlags = 0U; /**< HistoryFlag* bits: what changed since the traced slots were last updated. */
        UInt32 ImageIndex   = 0U; /**< Lighting and guide textures holding the previous image. */
        Lighting::FCameraParams Camera{};
        Lighting::FCameraParams PreviousCamera{}; /**< Camera of the previous image. */
        FPTSlotParams Slots{};                    /**< Slots as they stand before the frame. */

        /** @brief Lighting and guide textures holding the image once the frame is done. */
        [[nodiscard]] UInt32 GetShownImageIndex () const noexcept;

        /** @brief The slots traced are those from GetFirstSlot, GetSlotCount of them. */
        [[nodiscard]] UInt32 GetFirstSlot () const noexcept;
        [[nodiscard]] UInt32 GetSlotCount () const noexcept;
    };

    /** @brief Records that a slot was reprojected to InCamera: its other copy becomes the current one. */
    void MarkSlotReprojected ( FPTSlotParams &InOutSlots, UInt32 InSlot, const Lighting::FCameraParams &InCamera ) noexcept;

    /**
     * @class FTemporalAccumulationState
     * @brief Tracks the view each slot was traced from, the samples accumulated and the image shown.
     * @details A frame is planned, recorded, then committed once submitted: a frame that fails in between leaves the
     *          state as it was, and the next one is planned from it.
     */
    class FTemporalAccumulationState final
    {
    public:

        /**
         * @brief Plans the next frame.
         * @details A scene or image change discards the history. A camera move bounds it to the CameraLimit of the
         *          settings and an environment change to their LightingLimit. Both bounds also stay within half of
         *          TargetSamples (when there is a target), so that a change always resumes tracing and the new samples
         *          outweigh the kept ones before tracing stops again; a target of one sample leaves nothing to keep.
         *          Other settings of the denoiser show once every slot was filtered again: an image that reached its
         *          target resumes for that long.
         */
        [[nodiscard]] FPTFramePlan
        Plan ( const FPTViewKey &InViewKey, const Lighting::FCameraParams &InCamera, Bool bInSceneChanged ) noexcept;

        /** @brief Records that the planned frame was submitted. */
        void Commit ( const FPTFramePlan &InPlan ) noexcept;

        /** @brief Forces the next frame to restart accumulation from sample 0. */
        void ForceReset () noexcept;

        /** @brief Samples every pixel holds: the pixels of the slots visited last may hold one more. */
        [[nodiscard]] UInt32 GetSampleCount () const noexcept;

    private:

        /** @brief Whether a slot was last traced from this camera. */
        [[nodiscard]] Bool IsSlotSeenFrom ( UInt32 InSlot, const Lighting::FCameraParams &InCamera ) const noexcept;

        /** @brief Keeps at most InSampleLimit samples per pixel in the count. */
        void BoundSamples ( UInt32 InSampleLimit ) noexcept;

        /** @brief Chooses the slots of a frame that reuses its history, and what they may keep of it. */
        void PlanSlots ( FPTFramePlan &InOutPlan, UInt32 InHistoryBound ) const noexcept;

        FPTViewKey CachedView{};
        Bool bHistoryValid = false;

        Lighting::FCameraParams ImageCamera{};
        UInt32 ImageIndex = 0U;
        FPTSlotParams Slots{};
        TArray<UInt64, SlotCount> SlotGenerations{}; /**< Environment generation each slot was last traced under. */

        UInt32 SlotVisitCount = 0U; /**< Slots traced by the frames that reused their history. */
        UInt32 TraceCount     = 0U; /**< Frames that traced anything. */
        UInt32 SlotSamples    = 0U; /**< Samples accumulated, times SlotCount: a slot adds one. */
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/TemporalAccumulation.inl"

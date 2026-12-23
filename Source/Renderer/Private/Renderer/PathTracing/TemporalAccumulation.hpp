/**
 * @file TemporalAccumulation.hpp
 * @brief Decides what each frame traces and what it keeps of the past: slot rotation, history budget, sample count.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Matrix.hpp>
#include <Maths/Vec.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>
#include <Templates/Array.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace PathTracing
{

    /** Most samples a pixel keeps while the camera moves: reprojected history blurs a little each time. */
    inline constexpr UInt32 CameraHistoryLimit = 32U;
    /** Most samples a pixel keeps while the lighting changes: the past fades within this many of them. */
    inline constexpr UInt32 LightingHistoryLimit = 8U;

    /**
     * @struct FPTViewKey
     * @brief View and environment state deciding how much accumulated history stays reusable.
     * @details Projection, extent, bounce budget, accumulation mode and sky override describe a different
     *          image: any change discards the history. The view and the environment generation only move the
     *          camera or the light: the history is reprojected or faded instead (see Plan).
     */
    struct FPTViewKey final
    {
        Bool bHasActiveCamera        = false;
        Maths::FMat4x4f View         = Maths::FMat4x4f::Identity();
        Maths::FMat4x4f Projection   = Maths::FMat4x4f::Identity();
        UInt64 EnvironmentGeneration = 0ULL;
        RHI::FRHIExtent3D InternalExtent{};
        UInt32 MaxBounces = 1U;
        Bool bAccumulate  = true;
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
        Settled,   /**< Nothing moved since every slot was traced: one more sample for the pixels of one slot. */
        Moving,    /**< The camera or the light moved: one slot is reprojected and traced, the image follows. */
        Full,      /**< There is no history to reuse: every slot is traced. */
    };

    /**
     * @struct FPTFramePlan
     * @brief What one frame traces, and what it may reuse.
     */
    struct FPTFramePlan final
    {
        EPTFrameMode Mode   = EPTFrameMode::Full;
        UInt32 Slot         = 0U; /**< Slot a Settled or Moving frame traces. */
        UInt32 SampleIndex  = 0U; /**< Decorrelates the random stream from frame to frame. */
        UInt32 HistoryCount = 0U; /**< Most samples a reprojected pixel keeps. */
        UInt32 HistoryFlags = 0U; /**< HistoryFlag* bits: what changed since the slot was last updated. */
        UInt32 ImageIndex   = 0U; /**< Lighting and guide textures holding the previous image. */
        FPTCameraParams Camera{};
        FPTCameraParams PreviousCamera{}; /**< Camera of the previous image. */
        FPTSlotParams Slots{};            /**< Slots as they stand before the frame. */

        /** @brief Lighting and guide textures holding the image once the frame is done. */
        [[nodiscard]] UInt32 GetShownImageIndex () const noexcept;
    };

    /** @brief Records that a slot was reprojected to InCamera: its other copy becomes the current one. */
    void MarkSlotReprojected ( FPTSlotParams &InOutSlots, UInt32 InSlot, const FPTCameraParams &InCamera ) noexcept;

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
         * @details A scene or image change discards the history. A camera move bounds it to CameraHistoryLimit samples
         *          and an environment change to LightingHistoryLimit. Both bounds also stay within half of
         *          InTargetSamples (when there is a target), so that a change always resumes tracing and the new samples
         *          outweigh the kept ones before tracing stops again; a target of one sample leaves nothing to keep.
         */
        [[nodiscard]] FPTFramePlan Plan ( const FPTViewKey &InViewKey,
                                          const FPTCameraParams &InCamera,
                                          Bool bInSceneChanged,
                                          UInt32 InTargetSamples ) noexcept;

        /** @brief Records that the planned frame was submitted. */
        void Commit ( const FPTFramePlan &InPlan ) noexcept;

        /** @brief Forces the next frame to restart accumulation from sample 0. */
        void ForceReset () noexcept;

        /** @brief Samples every pixel holds: the pixels of the slots visited last may hold one more. */
        [[nodiscard]] UInt32 GetSampleCount () const noexcept;

    private:

        /** @brief Whether a slot was last traced from this camera. */
        [[nodiscard]] Bool IsSlotSeenFrom ( UInt32 InSlot, const FPTCameraParams &InCamera ) const noexcept;

        /** @brief Keeps at most InSampleLimit samples per pixel in the count. */
        void BoundSamples ( UInt32 InSampleLimit ) noexcept;

        /** @brief Chooses the slot of a frame that reuses its history, and what the slot may keep of it. */
        void PlanSlot ( FPTFramePlan &InOutPlan, UInt32 InHistoryBound ) const noexcept;

        FPTViewKey CachedView{};
        Bool bHistoryValid = false;

        FPTCameraParams ImageCamera{};
        UInt32 ImageIndex = 0U;
        FPTSlotParams Slots{};
        TArray<UInt64, SlotCount> SlotGenerations{}; /**< Environment generation each slot was last traced under. */

        UInt32 SlotVisitCount = 0U; /**< Frames that traced a single slot. */
        UInt32 TraceCount     = 0U; /**< Frames that traced anything. */
        UInt32 SlotSamples    = 0U; /**< Samples accumulated, times SlotCount: a slot adds one. */
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/TemporalAccumulation.inl"

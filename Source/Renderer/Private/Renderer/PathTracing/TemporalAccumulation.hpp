/**
 * @file TemporalAccumulation.hpp
 * @brief View-key change detection, history budget, ping-pong index tracking and sample counting for path tracing.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Matrix.hpp>
#include <Maths/Vec.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace PathTracing
{

    /** Most samples a pixel keeps while the camera moves: reprojected history blurs a little each frame. */
    inline constexpr UInt32 CameraHistoryLimit = 32U;
    /** Most samples a pixel keeps while the lighting changes: the past fades within this many frames. */
    inline constexpr UInt32 LightingHistoryLimit = 8U;

    /**
     * @struct FPTViewKey
     * @brief View and environment state deciding how much accumulated history stays reusable.
     * @details Projection, extent, bounce budget, accumulation mode and sky override describe a different
     *          image: any change discards the history. The view and the environment generation only move the
     *          camera or the light: the history is reprojected or faded instead (see Apply).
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
     * @class FTemporalAccumulationState
     * @brief Owns view-key snapshots, ping-pong buffer indices and sample counters.
     */
    class FTemporalAccumulationState final
    {
    public:

        /**
         * @brief Resets the sample counter on a scene or image change, bounds it to CameraHistoryLimit when the
         *        camera moved and to LightingHistoryLimit when the environment changed.
         * @details Both bounds also stay below half of InTargetSamples (when there is a target), so that a change
         *          always resumes tracing and the new samples outweigh the kept ones before tracing stops again.
         * @return Whether the history was discarded.
         */
        [[nodiscard]] Bool
        Apply ( const FPTViewKey &InViewKey, Bool bInSceneChanged, Bool bInAccumulate, UInt32 InTargetSamples ) noexcept;

        /** @brief Advances ping-pong indices and sample counters after a successful GPU submit. */
        void Commit ( Bool bInAccumulate, Bool bInTracedSample ) noexcept;

        /** @brief Forces the next frame to restart accumulation from sample 0. */
        void ForceReset () noexcept;

        [[nodiscard]] UInt32 GetSampleCount () const noexcept;
        [[nodiscard]] UInt32 GetWriteIndex () const noexcept;
        [[nodiscard]] UInt32 GetReadIndex () const noexcept;
        [[nodiscard]] UInt32 GetLastWrittenIndex () const noexcept;
        [[nodiscard]] UInt32 GetRngSeedCounter () const noexcept;

        /** @brief Whether the last Apply kept the history across an environment change (the light moved). */
        [[nodiscard]] Bool HasLightingChanged () const noexcept;

    private:

        FPTViewKey CachedView{};
        Bool bHasView         = false;
        Bool bForceReset      = true;
        Bool bLightingChanged = false;

        UInt32 SampleCount      = 0U;
        UInt32 WriteIndex       = 0U;
        UInt32 LastWrittenIndex = 0U;
        UInt32 RngSeedCounter   = 0U;
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/TemporalAccumulation.inl"

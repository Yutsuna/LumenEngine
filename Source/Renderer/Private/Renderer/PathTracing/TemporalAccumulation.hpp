/**
 * @file TemporalAccumulation.hpp
 * @brief View-key change detection, ping-pong slot tracking and sample counting for path tracing.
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

    /**
     * @struct FPTViewKey
     * @brief Exact view and environment state gating temporal accumulation reuse.
     */
    struct FPTViewKey final
    {
        Bool bHasActiveCamera        = false;
        Maths::FMat4x4f View         = Maths::FMat4x4f::Identity();
        Maths::FMat4x4f Projection   = Maths::FMat4x4f::Identity();
        UInt64 EnvironmentGeneration = 0ULL;
        RHI::FRHIExtent3D InternalExtent{};
        Float32 Exposure  = 1.0F;
        UInt32 MaxBounces = 1U;
        Bool bAccumulate  = true;
        TOptional<Maths::FVec3f> SkyOverride{};

        [[nodiscard]] Bool operator==( const FPTViewKey &InOther ) const noexcept;
    };

    /**
     * @class FTemporalAccumulationState
     * @brief Owns view-key snapshots, ping-pong buffer indices and sample counters.
     */
    class FTemporalAccumulationState final
    {
    public:

        /** @brief Resets the sample counter on any scene, view or budget change. */
        [[nodiscard]] Bool Apply ( const FPTViewKey &InViewKey, Bool bInSceneChanged, Bool bInAccumulate ) noexcept;

        /** @brief Advances ping-pong indices and sample counters after a successful GPU submit. */
        void Commit ( Bool bInAccumulate, Bool bInTracedSample ) noexcept;

        /** @brief Forces the next frame to restart accumulation from sample 0. */
        void ForceReset () noexcept;

        [[nodiscard]] UInt32 GetSampleCount () const noexcept;
        [[nodiscard]] UInt32 GetWriteIndex () const noexcept;
        [[nodiscard]] UInt32 GetReadIndex () const noexcept;
        [[nodiscard]] UInt32 GetLastWrittenIndex () const noexcept;
        [[nodiscard]] UInt32 GetRngSeedCounter () const noexcept;

    private:

        FPTViewKey CachedView{};
        Bool bHasView    = false;
        Bool bForceReset = true;

        UInt32 SampleCount      = 0U;
        UInt32 WriteIndex       = 0U;
        UInt32 LastWrittenIndex = 0U;
        UInt32 RngSeedCounter   = 0U;
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/TemporalAccumulation.inl"

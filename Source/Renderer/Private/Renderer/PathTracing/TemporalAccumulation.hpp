/**
 * @file TemporalAccumulation.hpp
 * @brief Exact scene/view change detection and ping-pong sample tracking for path tracing.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Matrix.hpp>
#include <Maths/Vec.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <Rendering/RenderRecords.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

#include <Memory/Span.hpp>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @struct FPTViewKey
     * @brief Exact view/environment state gating temporal accumulation reuse.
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
     * @brief Owns exact scene/view snapshots, ping-pong buffer slots and the sample counter.
     */
    class FTemporalAccumulationState final
    {
    public:

        /**
         * @brief Compares the snapshot against the previous scene; updates the cached scene on change.
         * @return True when the scene changed and the BVH/SSBOs must rebuild.
         */
        [[nodiscard]] Bool UpdateSceneKey ( TSpan<const FRenderMeshRecord> InMeshes,
                                            TSpan<const FRenderTransformRecord> InTransforms,
                                            UInt64 InAssetRevision ) noexcept;

        /**
         * @brief Updates view tracking and resets the accumulation counter on any scene/view change.
         * @return True when accumulation was reset to sample 0.
         */
        [[nodiscard]] Bool Apply ( const FPTViewKey &InViewKey, Bool bInSceneChanged, Bool bInAccumulate ) noexcept;

        /** @brief Advances ping-pong indices and the sample counter after a successful GPU submit. */
        void Commit ( Bool bInAccumulate, Bool bInTracedSample ) noexcept;

        /** @brief Forces the next frame to restart accumulation from sample 0. */
        void ForceReset () noexcept;

        [[nodiscard]] UInt32 GetSampleCount () const noexcept;
        [[nodiscard]] UInt32 GetWriteIndex () const noexcept;
        [[nodiscard]] UInt32 GetReadIndex () const noexcept;
        [[nodiscard]] UInt32 GetLastWrittenIndex () const noexcept;
        [[nodiscard]] UInt32 GetRngSeedCounter () const noexcept;

    private:

        TVector<FRenderMeshRecord> CachedMeshes;
        TVector<FRenderTransformRecord> CachedTransforms;
        UInt64 CachedAssetRevision = 0ULL;
        Bool bHasScene             = false;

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

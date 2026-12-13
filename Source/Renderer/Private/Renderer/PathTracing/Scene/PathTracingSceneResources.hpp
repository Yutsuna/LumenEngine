/**
 * @file PathTracingSceneResources.hpp
 * @brief Scene GPU resources facade: change gating, scene extraction and SSBO upload for path tracing.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>
#include <RHI/Bindings/IRHIBindingLayout.hpp>
#include <RHI/Bindings/IRHIBindingSet.hpp>
#include <RHI/Resources/IRHIBuffer.hpp>
#include <Renderer/Execution/RenderFrameInput.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>
#include <Renderer/PathTracing/Scene/PathTracingSceneChangeTracker.hpp>
#include <Rendering/RenderRecords.hpp>
#include <Templates/Array.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

class FRendererAssets;

namespace RHI
{

    class IRHIDevice;
    class IRHICommandList;
    class IRHIQueue;

} // namespace RHI

namespace PathTracing
{

    /**
     * @class FPTSceneGpuResources
     * @brief Owns scene storage buffers, their binding set and BVH upload synchronization.
     * @details The facade only: change gating lives in FPTSceneChangeTracker, packed-scene extraction in
     *          FPTSceneExtractor and the staged SSBO upload in FPTSceneGpuUploader. This class owns the
     *          resulting buffers, binding set and counts between frames.
     */
    class FPTSceneGpuResources final
    {
    public:

        [[nodiscard]] static TExpected<FPTSceneGpuResources, FRendererError>
        Create ( RHI::IRHIDevice &InDevice,
                 TSharedRef<RHI::IRHIBindingLayout> InSceneLayout,
                 TSpan<const UInt32> InBufferSlots ) noexcept;

        FPTSceneGpuResources ( const FPTSceneGpuResources & )           = delete;
        FPTSceneGpuResources &operator=( const FPTSceneGpuResources & ) = delete;
        FPTSceneGpuResources ( FPTSceneGpuResources && )                = default;
        FPTSceneGpuResources &operator=( FPTSceneGpuResources && )      = default;
        ~FPTSceneGpuResources ()                                        = default;

    public:

        /** @brief Rebuilds the BVH and uploads SSBOs when the scene snapshot or asset revision changed. */
        [[nodiscard]] TExpected<Bool, FRendererError> SyncAndUploadIfNeeded ( RHI::IRHIDevice &InDevice,
                                                                              RHI::IRHIQueue &InQueue,
                                                                              const FRenderFrameInput &InFrame,
                                                                              const FRendererAssets &InAssets ) noexcept;

        /** @brief Emits initial Common -> ShaderResource buffer barriers after a scene upload. */
        [[nodiscard]] TExpected<void, FRendererError> RecordBarriersIfNeeded ( RHI::IRHICommandList &InCommandList ) noexcept;

        [[nodiscard]] const TSharedRef<RHI::IRHIBindingSet> &GetBindingSet () const noexcept;
        [[nodiscard]] const FPTSceneCounts &GetCounts () const noexcept;
        [[nodiscard]] TSpan<const UInt32> GetSlotOrder () const noexcept;

    private:

        FPTSceneGpuResources ( TSharedRef<RHI::IRHIBindingLayout> InSceneLayout,
                               TSharedRef<RHI::IRHIBindingSet> InEmptyBindingSet,
                               const TArray<UInt32, SceneBufferSlotCount> &InSlotOrder ) noexcept;

        [[nodiscard]] TExpected<void, FRendererError> RebuildAndUpload ( RHI::IRHIDevice &InDevice,
                                                                         RHI::IRHIQueue &InQueue,
                                                                         const FRenderFrameInput &InFrame,
                                                                         const FRendererAssets &InAssets ) noexcept;

        TSharedRef<RHI::IRHIBindingLayout> SceneBindingLayout;
        TSharedRef<RHI::IRHIBindingSet> BindingSet;
        TArray<UInt32, SceneBufferSlotCount> SlotOrder{};
        TArray<TOptional<TSharedRef<RHI::IRHIBuffer>>, SceneBufferSlotCount> Buffers{};
        FPTSceneCounts Counts{};
        Bool bNeedsBarrier = false;

        FPTSceneChangeTracker ChangeTracker;
        TVector<FRenderGeometryId> WarnedMissingGeometries;
        TVector<FRenderMaterialId> WarnedFallbackMaterials;
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingSceneResources.inl"

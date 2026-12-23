/**
 * @file PathTracingSceneGpuUploader.hpp
 * @brief Uploads a packed path tracing scene into its six storage buffers and binding set.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Memory/SharedPtr.hpp>
#include <RHI/Bindings/IRHIBindingLayout.hpp>
#include <RHI/Bindings/IRHIBindingSet.hpp>
#include <RHI/Resources/IRHIBuffer.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvh.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>
#include <Templates/Array.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace RHI
{

    struct FRHIUploadAllocation;
    class IRHIDevice;
    class IRHIQueue;

} // namespace RHI

namespace PathTracing
{

    /**
     * @struct FPTSceneGpuUpload
     * @brief The uploaded scene of one rebuild: its six storage buffers, their binding set and their counts.
     */
    struct FPTSceneGpuUpload final
    {
        TArray<TOptional<TSharedRef<RHI::IRHIBuffer>>, SceneBufferSlotCount> Buffers{};
        TSharedRef<RHI::IRHIBindingSet> BindingSet;
        FPTSceneCounts Counts{};
    };

    /**
     * @class FPTSceneGpuUploader
     * @brief Stages the packed scene through one upload allocation and publishes it as bound SSBOs.
     * @details Borrows the device, queue, scene binding layout, slot order and packed scene; only the BVH is
     *          copied, into the node layout the shaders read.
     *          Every slot gets a real device buffer; an empty scene buffer is staged from zeroed dummy
     *          bytes. The staged copies run on the queue and are waited on before returning, so the
     *          published binding set is safe to record in the same frame.
     */
    class FPTSceneGpuUploader final
    {
    public:

        FPTSceneGpuUploader ( RHI::IRHIDevice &InDevice,
                              RHI::IRHIQueue &InQueue,
                              const TSharedRef<RHI::IRHIBindingLayout> &InSceneLayout,
                              const TArray<UInt32, SceneBufferSlotCount> &InSlotOrder,
                              UInt64 InMaxBufferBytes,
                              const FPTScene &InScene ) noexcept;

        FPTSceneGpuUploader ( const FPTSceneGpuUploader & )           = delete;
        FPTSceneGpuUploader &operator=( const FPTSceneGpuUploader & ) = delete;

        /**
         * @brief Stages, copies and binds the six scene buffers of the borrowed scene.
         * @return The created buffers, binding set and counts, or failure on any device limit or RHI call.
         */
        [[nodiscard]] TExpected<FPTSceneGpuUpload, FRendererError> Upload () noexcept;

    private:

        struct FStorageBufferSpec final
        {
            UInt32 Slot          = 0U;
            const void *Data     = nullptr;
            UInt64 ByteSize      = 0ULL;
            const AnsiChar *Name = "";
        };

        [[nodiscard]] TArray<FStorageBufferSpec, SceneBufferSlotCount> BuildBufferSpecs () const noexcept;

        TExpected<void, FRendererError> ComputeStagingLayout ( const TArray<FStorageBufferSpec, SceneBufferSlotCount> &InSpecs,
                                                               TArray<UInt64, SceneBufferSlotCount> &OutUploadSizes,
                                                               TArray<UInt64, SceneBufferSlotCount> &OutStagingOffsets,
                                                               UInt64 &OutTotalStagingBytes ) const noexcept;

        [[nodiscard]] TExpected<void, FRendererError>
        FillStagingAndCreateBuffers ( const TArray<FStorageBufferSpec, SceneBufferSlotCount> &InSpecs,
                                      const TArray<UInt64, SceneBufferSlotCount> &InUploadSizes,
                                      const TArray<UInt64, SceneBufferSlotCount> &InStagingOffsets,
                                      const RHI::FRHIUploadAllocation &InAllocation,
                                      TArray<TOptional<TSharedRef<RHI::IRHIBuffer>>, SceneBufferSlotCount> &OutBuffers ) noexcept;

        [[nodiscard]] TExpected<void, FRendererError>
        CopyStagedBuffers ( const RHI::FRHIUploadAllocation &InAllocation,
                            const TArray<TOptional<TSharedRef<RHI::IRHIBuffer>>, SceneBufferSlotCount> &InBuffers,
                            const TArray<UInt64, SceneBufferSlotCount> &InUploadSizes,
                            const TArray<UInt64, SceneBufferSlotCount> &InStagingOffsets ) noexcept;

        [[nodiscard]] TExpected<TSharedRef<RHI::IRHIBindingSet>, FRendererError>
        WriteBindingSet ( const TArray<FStorageBufferSpec, SceneBufferSlotCount> &InSpecs,
                          const TArray<UInt64, SceneBufferSlotCount> &InUploadSizes,
                          const TArray<TOptional<TSharedRef<RHI::IRHIBuffer>>, SceneBufferSlotCount> &InBuffers ) noexcept;

        RHI::IRHIDevice &Device;
        RHI::IRHIQueue &Queue;
        const TSharedRef<RHI::IRHIBindingLayout> &SceneBindingLayout;
        const TArray<UInt32, SceneBufferSlotCount> &SlotOrder;
        UInt64 MaxBufferBytes;
        const FPTScene &Scene;
        TVector<FPTPackedBvhNode> PackedNodes;
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingSceneGpuUploader.inl"

/**
 * @file PathTracingSceneGpuUploader.cpp
 * @brief Implements the staging, GPU copy and binding of the packed path tracing scene buffers.
 */

#include <Renderer/PathTracing/Scene/PathTracingSceneGpuUploader.hpp>

#include <RHI/Bindings/RHIBindingWrite.hpp>
#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Memory/IRHIUploadAllocator.hpp>
#include <RHI/Memory/RHIMemoryClass.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Queue/RHISubmitDesc.hpp>
#include <RHI/Resources/RHIBufferDesc.hpp>
#include <RHI/Utilities/RHICheckedMath.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Frame/RenderScopedUploadRange.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvhPacker.hpp>
#include <String/StringUtils.hpp>

#include <cstring>
#include <format>
#include <utility>

/**
 * Private
 */

namespace
{

constexpr Lumen::UInt64 MinimumDummyBufferBytes    = 16ULL;
constexpr Lumen::Float64 SceneUploadTimeoutSeconds = 1.0;

/* */

Lumen::PathTracing::FPTSceneCounts MakeSceneCounts ( const Lumen::PathTracing::FPTScene &InScene,
                                                     const Lumen::USize InPackedNodeCount ) noexcept
{
    return Lumen::PathTracing::FPTSceneCounts{
        .NodeCount     = static_cast<Lumen::UInt32>( InPackedNodeCount ),
        .TriangleCount = static_cast<Lumen::UInt32>( InScene.Triangles.size() ),
        .SurfaceCount  = static_cast<Lumen::UInt32>( InScene.Surfaces.size() ),
        .EmissiveCount = static_cast<Lumen::UInt32>( InScene.Emissives.size() ),
        .EmissivePower = InScene.EmissivePower,
    };
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::PathTracing::FPTSceneGpuUpload, Lumen::FRendererError>
Lumen::PathTracing::FPTSceneGpuUploader::Upload () noexcept
{
    /**
     * INFO: One staging allocation holds the six buffers back to back, and the layout is validated against
     *       the device limit before any buffer is created: an oversized scene fails with no partial buffers.
     */

    LUMEN_EXPECT( Packed, PackBvhNodes( { Scene.Nodes.data(), Scene.Nodes.size() } ) );
    PackedNodes = std::move( Packed );

    const TArray<FStorageBufferSpec, SceneBufferSlotCount> Specs = BuildBufferSpecs();

    TArray<UInt64, SceneBufferSlotCount> UploadSizes{};
    TArray<UInt64, SceneBufferSlotCount> StagingOffsets{};
    UInt64 TotalStagingBytes = 0ULL;
    LUMEN_TRY( ComputeStagingLayout( Specs, UploadSizes, StagingOffsets, TotalStagingBytes ) );

    LUMEN_EXPECT( UploadAllocator, Device.CreateUploadAllocator( TotalStagingBytes ) );
    LUMEN_EXPECT( Staging, UploadAllocator->Allocate( Lumen::RHI::FRHIAllocationDesc{
                               .Size        = TotalStagingBytes,
                               .Alignment   = 16ULL,
                               .MemoryClass = Lumen::RHI::ERHIMemoryClass::Upload,
                           } ) );

    FScopedUploadRange UploadRange( UploadAllocator, std::move( Staging ) );
    const RHI::FRHIUploadAllocation &Allocation = UploadRange.GetAllocation();

    TArray<TOptional<TSharedRef<RHI::IRHIBuffer>>, SceneBufferSlotCount> NewBuffers{};
    LUMEN_TRY( FillStagingAndCreateBuffers( Specs, UploadSizes, StagingOffsets, Allocation, NewBuffers ) );
    LUMEN_TRY( CopyStagedBuffers( Allocation, NewBuffers, UploadSizes, StagingOffsets ) );
    UploadRange.Free();

    LUMEN_EXPECT( CreatedBindingSet, WriteBindingSet( Specs, UploadSizes, NewBuffers ) );
    return FPTSceneGpuUpload{
        .Buffers    = std::move( NewBuffers ),
        .BindingSet = std::move( CreatedBindingSet ),
        .Counts     = MakeSceneCounts( Scene, PackedNodes.size() ),
    };
}

/**
 * Private
 */

Lumen::TArray<Lumen::PathTracing::FPTSceneGpuUploader::FStorageBufferSpec, Lumen::PathTracing::SceneBufferSlotCount>
Lumen::PathTracing::FPTSceneGpuUploader::BuildBufferSpecs () const noexcept
{
    using ESlot = Lumen::PathTracing::EPTSceneBufferSlot;
    return {
        {
            {
                .Slot     = SlotOrder[static_cast<Lumen::USize>( ESlot::Nodes )],
                .Data     = PackedNodes.data(),
                .ByteSize = static_cast<Lumen::UInt64>( PackedNodes.size() ) * sizeof( Lumen::PathTracing::FPTPackedBvhNode ),
                .Name     = "Nodes",
            },
            {
                .Slot = SlotOrder[static_cast<Lumen::USize>( ESlot::Triangles )],
                .Data = Scene.Triangles.data(),
                .ByteSize =
                    static_cast<Lumen::UInt64>( Scene.Triangles.size() ) * sizeof( Lumen::PathTracing::FPTPackedTriangle ),
                .Name = "Triangles",
            },
            {
                .Slot     = SlotOrder[static_cast<Lumen::USize>( ESlot::Normals )],
                .Data     = Scene.Normals.data(),
                .ByteSize = static_cast<Lumen::UInt64>( Scene.Normals.size() ) * sizeof( Lumen::PathTracing::FPTPackedNormal ),
                .Name     = "Normals",
            },
            {
                .Slot     = SlotOrder[static_cast<Lumen::USize>( ESlot::NormalIndices )],
                .Data     = Scene.NormalIndices.data(),
                .ByteSize = static_cast<Lumen::UInt64>( Scene.NormalIndices.size() ) * sizeof( Lumen::UInt32 ),
                .Name     = "NormalIndices",
            },
            {
                .Slot     = SlotOrder[static_cast<Lumen::USize>( ESlot::Surfaces )],
                .Data     = Scene.Surfaces.data(),
                .ByteSize = static_cast<Lumen::UInt64>( Scene.Surfaces.size() ) * sizeof( Lumen::PathTracing::FPTPackedSurface ),
                .Name     = "Surfaces",
            },
            {
                .Slot = SlotOrder[static_cast<Lumen::USize>( ESlot::Emissives )],
                .Data = Scene.Emissives.data(),
                .ByteSize =
                    static_cast<Lumen::UInt64>( Scene.Emissives.size() ) * sizeof( Lumen::PathTracing::FPTPackedEmissive ),
                .Name = "Emissives",
            },
        },
    };
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::PathTracing::FPTSceneGpuUploader::ComputeStagingLayout ( const TArray<FStorageBufferSpec, SceneBufferSlotCount> &InSpecs,
                                                                TArray<UInt64, SceneBufferSlotCount> &OutUploadSizes,
                                                                TArray<UInt64, SceneBufferSlotCount> &OutStagingOffsets,
                                                                UInt64 &OutTotalStagingBytes ) const noexcept
{
    OutTotalStagingBytes = 0ULL;
    for ( USize Index = 0ULL; Index < SceneBufferSlotCount; ++Index )
    {
        const UInt64 UploadBytes = InSpecs[Index].ByteSize > 0ULL ? InSpecs[Index].ByteSize : MinimumDummyBufferBytes;
        if ( UploadBytes > MaxBufferBytes ) [[unlikely]]
        {
            FString Message = std::format( "Path tracing storage buffer '{}' requires {} bytes, exceeding device limit {}",
                                           InSpecs[Index].Name, ToString( UploadBytes ), ToString( MaxBufferBytes ) );
            return RendererFailure( ERendererError::CapacityExceeded, std::move( Message ) );
        }

        const TOptional<UInt64> NextTotal = RHI::RHICheckedAdd( OutTotalStagingBytes, UploadBytes );
        if ( not NextTotal or *NextTotal > MaxBufferBytes ) [[unlikely]]
        {
            FString Message =
                std::format( "Path tracing scene staging upload exceeds device buffer limit of {}", ToString( MaxBufferBytes ) );
            return RendererFailure( ERendererError::CapacityExceeded, std::move( Message ) );
        }

        OutUploadSizes[Index]    = UploadBytes;
        OutStagingOffsets[Index] = OutTotalStagingBytes;
        OutTotalStagingBytes     = *NextTotal;
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTSceneGpuUploader::FillStagingAndCreateBuffers (
    const TArray<FStorageBufferSpec, SceneBufferSlotCount> &InSpecs,
    const TArray<UInt64, SceneBufferSlotCount> &InUploadSizes,
    const TArray<UInt64, SceneBufferSlotCount> &InStagingOffsets,
    const RHI::FRHIUploadAllocation &InAllocation,
    TArray<TOptional<TSharedRef<RHI::IRHIBuffer>>, SceneBufferSlotCount> &OutBuffers ) noexcept
{
    /**
     * INFO: An empty scene buffer still gets a real device buffer staged from zeroed dummy bytes, because
     *       the binding set writes all six slots unconditionally.
     */

    static constexpr Byte DummyZero[MinimumDummyBufferBytes]{};

    for ( USize Index = 0ULL; Index < SceneBufferSlotCount; ++Index )
    {
        const void *SourceBytes = InSpecs[Index].ByteSize > 0ULL ? InSpecs[Index].Data : static_cast<const void *>( DummyZero );
        std::memcpy( InAllocation.MappedData.data() + static_cast<Lumen::USize>( InStagingOffsets[Index] ), SourceBytes,
                     static_cast<Lumen::USize>( InUploadSizes[Index] ) );

        const RHI::FRHIBufferDesc BufferDesc = {
            .Size         = InUploadSizes[Index],
            .Usage        = RHI::ERHIResourceUsage::ShaderResource | RHI::ERHIResourceUsage::CopyDestination,
            .MemoryClass  = RHI::ERHIMemoryClass::DeviceLocal,
            .InitialState = RHI::ERHIResourceState::Common,
        };
        LUMEN_EXPECT( CreatedBuffer, Device.CreateBuffer( BufferDesc ) );
        OutBuffers[Index].Emplace( std::move( CreatedBuffer ) );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTSceneGpuUploader::CopyStagedBuffers (
    const RHI::FRHIUploadAllocation &InAllocation,
    const TArray<TOptional<TSharedRef<RHI::IRHIBuffer>>, SceneBufferSlotCount> &InBuffers,
    const TArray<UInt64, SceneBufferSlotCount> &InUploadSizes,
    const TArray<UInt64, SceneBufferSlotCount> &InStagingOffsets ) noexcept
{
    /**
     * INFO: The copies are submitted at the queue's next timeline value and waited on, so the staged upload
     *       buffer is only reset (and later freed by the caller) once every copy has completed. The frames in flight
     *       end first: they still read the buffers replaced here, and hold the timeline values in between.
     */

    LUMEN_EXPECT( CommandAllocator, Device.CreateCommandAllocator( Queue.GetType() ) );
    LUMEN_EXPECT( CommandList, Device.CreateCommandList( CommandAllocator ) );
    LUMEN_TRY( CommandList->Begin() );

    for ( USize Index = 0ULL; Index < SceneBufferSlotCount; ++Index )
    {
        LUMEN_TRY( CommandList->CopyBuffer( InAllocation.Buffer, *InBuffers[Index],
                                            RHI::FRHIBufferCopy{ .SourceOffset      = InStagingOffsets[Index],
                                                                 .DestinationOffset = 0ULL,
                                                                 .Size              = InUploadSizes[Index] } ) );
    }

    LUMEN_TRY( CommandList->End() );
    LUMEN_TRY( Queue.WaitIdle() );

    const UInt64 LastCompleted = Queue.GetCompletedValue().Value;
    if ( LastCompleted == ~0ULL ) [[unlikely]]
    {
        return RendererFailure( ERendererError::RHIError, "Queue completion timeline saturated during scene upload." );
    }

    RHI::FRHISubmitDesc Submit;
    Submit.CommandLists.push_back( CommandList );
    Submit.Completion = { LastCompleted + 1ULL };

    LUMEN_TRY( Queue.Submit( Submit ) );
    LUMEN_TRY( Queue.Wait( Submit.Completion, SceneUploadTimeoutSeconds ) );
    LUMEN_TRY( CommandAllocator->Reset( Queue.GetCompletedValue() ) );

    return {};
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIBindingSet>, Lumen::FRendererError>
Lumen::PathTracing::FPTSceneGpuUploader::WriteBindingSet (
    const TArray<FStorageBufferSpec, SceneBufferSlotCount> &InSpecs,
    const TArray<UInt64, SceneBufferSlotCount> &InUploadSizes,
    const TArray<TOptional<TSharedRef<RHI::IRHIBuffer>>, SceneBufferSlotCount> &InBuffers ) noexcept
{
    LUMEN_EXPECT( CreatedBindingSet, Device.CreateBindingSet( SceneBindingLayout ) );
    TArray<Lumen::RHI::FRHIBindingWrite, SceneBufferSlotCount> Writes{};

    for ( USize Index = 0ULL; Index < SceneBufferSlotCount; ++Index )
    {
        Writes[Index] = RHI::FRHIBindingWrite{
            .Slot     = InSpecs[Index].Slot,
            .Resource = RHI::FRHIBufferBinding{ .Buffer = *InBuffers[Index], .Offset = 0ULL, .Size = InUploadSizes[Index] },
        };
    }

    LUMEN_TRY( CreatedBindingSet->Write( { Writes.data(), Writes.size() } ) );
    return CreatedBindingSet;
}

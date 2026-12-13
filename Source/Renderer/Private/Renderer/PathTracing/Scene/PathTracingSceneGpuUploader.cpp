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

Lumen::PathTracing::FPTSceneCounts MakeSceneCounts ( const Lumen::PathTracing::FPTScene &InScene ) noexcept
{
    return Lumen::PathTracing::FPTSceneCounts{
        .NodeCount     = static_cast<Lumen::UInt32>( InScene.Nodes.size() ),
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

    Lumen::FScopedUploadRange UploadRange( UploadAllocator, std::move( Staging ) );
    const Lumen::RHI::FRHIUploadAllocation &Allocation = UploadRange.GetAllocation();

    TArray<TOptional<TSharedRef<RHI::IRHIBuffer>>, SceneBufferSlotCount> NewBuffers{};
    LUMEN_TRY( FillStagingAndCreateBuffers( Specs, UploadSizes, StagingOffsets, Allocation, NewBuffers ) );
    LUMEN_TRY( CopyStagedBuffers( Allocation, NewBuffers, UploadSizes, StagingOffsets ) );
    UploadRange.Free();

    LUMEN_EXPECT( CreatedBindingSet, WriteBindingSet( Specs, UploadSizes, NewBuffers ) );
    return FPTSceneGpuUpload{
        .Buffers    = std::move( NewBuffers ),
        .BindingSet = std::move( CreatedBindingSet ),
        .Counts     = MakeSceneCounts( Scene ),
    };
}

/**
 * Private
 */

Lumen::TArray<Lumen::PathTracing::FPTSceneGpuUploader::FStorageBufferSpec, Lumen::PathTracing::SceneBufferSlotCount>
Lumen::PathTracing::FPTSceneGpuUploader::BuildBufferSpecs () const noexcept
{
    using ESlot = Lumen::PathTracing::EPTSceneBufferSlot;
    return { {
        {
            .Slot     = SlotOrder[static_cast<Lumen::USize>( ESlot::Nodes )],
            .Data     = Scene.Nodes.data(),
            .ByteSize = static_cast<Lumen::UInt64>( Scene.Nodes.size() ) * sizeof( Lumen::PathTracing::FPTBvhNode ),
            .Name     = "Nodes",
        },
        {
            .Slot     = SlotOrder[static_cast<Lumen::USize>( ESlot::Triangles )],
            .Data     = Scene.Triangles.data(),
            .ByteSize = static_cast<Lumen::UInt64>( Scene.Triangles.size() ) * sizeof( Lumen::PathTracing::FPTPackedTriangle ),
            .Name     = "Triangles",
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
            .Slot     = SlotOrder[static_cast<Lumen::USize>( ESlot::Emissives )],
            .Data     = Scene.Emissives.data(),
            .ByteSize = static_cast<Lumen::UInt64>( Scene.Emissives.size() ) * sizeof( Lumen::PathTracing::FPTPackedEmissive ),
            .Name     = "Emissives",
        },
    } };
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTSceneGpuUploader::ComputeStagingLayout (
    const Lumen::TArray<FStorageBufferSpec, Lumen::PathTracing::SceneBufferSlotCount> &InSpecs,
    Lumen::TArray<Lumen::UInt64, Lumen::PathTracing::SceneBufferSlotCount> &OutUploadSizes,
    Lumen::TArray<Lumen::UInt64, Lumen::PathTracing::SceneBufferSlotCount> &OutStagingOffsets,
    Lumen::UInt64 &OutTotalStagingBytes ) const noexcept
{
    OutTotalStagingBytes = 0ULL;
    for ( Lumen::USize Index = 0ULL; Index < Lumen::PathTracing::SceneBufferSlotCount; ++Index )
    {
        const Lumen::UInt64 UploadBytes = InSpecs[Index].ByteSize > 0ULL ? InSpecs[Index].ByteSize : MinimumDummyBufferBytes;
        if ( UploadBytes > MaxBufferBytes ) [[unlikely]]
        {
            Lumen::FString Message =
                std::format( "Path tracing storage buffer '{}' requires {} bytes, exceeding device limit {}", InSpecs[Index].Name,
                             Lumen::ToString( UploadBytes ), Lumen::ToString( MaxBufferBytes ) );
            return Lumen::RendererFailure( Lumen::ERendererError::CapacityExceeded, std::move( Message ) );
        }

        const Lumen::TOptional<Lumen::UInt64> NextTotal = Lumen::RHI::RHICheckedAdd( OutTotalStagingBytes, UploadBytes );
        if ( not NextTotal or *NextTotal > MaxBufferBytes ) [[unlikely]]
        {
            Lumen::FString Message = std::format( "Path tracing scene staging upload exceeds device buffer limit of {}",
                                                  Lumen::ToString( MaxBufferBytes ) );
            return Lumen::RendererFailure( Lumen::ERendererError::CapacityExceeded, std::move( Message ) );
        }

        OutUploadSizes[Index]    = UploadBytes;
        OutStagingOffsets[Index] = OutTotalStagingBytes;
        OutTotalStagingBytes     = *NextTotal;
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTSceneGpuUploader::FillStagingAndCreateBuffers (
    const Lumen::TArray<FStorageBufferSpec, Lumen::PathTracing::SceneBufferSlotCount> &InSpecs,
    const Lumen::TArray<Lumen::UInt64, Lumen::PathTracing::SceneBufferSlotCount> &InUploadSizes,
    const Lumen::TArray<Lumen::UInt64, Lumen::PathTracing::SceneBufferSlotCount> &InStagingOffsets,
    const Lumen::RHI::FRHIUploadAllocation &InAllocation,
    Lumen::TArray<Lumen::TOptional<Lumen::TSharedRef<Lumen::RHI::IRHIBuffer>>, Lumen::PathTracing::SceneBufferSlotCount>
        &OutBuffers ) noexcept
{
    /**
     * INFO: An empty scene buffer still gets a real device buffer staged from zeroed dummy bytes, because
     *       the binding set writes all six slots unconditionally.
     */

    static constexpr Lumen::Byte DummyZero[MinimumDummyBufferBytes]{};

    for ( Lumen::USize Index = 0ULL; Index < Lumen::PathTracing::SceneBufferSlotCount; ++Index )
    {
        const void *SourceBytes = InSpecs[Index].ByteSize > 0ULL ? InSpecs[Index].Data : static_cast<const void *>( DummyZero );
        std::memcpy( InAllocation.MappedData.data() + static_cast<Lumen::USize>( InStagingOffsets[Index] ), SourceBytes,
                     static_cast<Lumen::USize>( InUploadSizes[Index] ) );

        const Lumen::RHI::FRHIBufferDesc BufferDesc{
            .Size         = InUploadSizes[Index],
            .Usage        = Lumen::RHI::ERHIResourceUsage::ShaderResource | Lumen::RHI::ERHIResourceUsage::CopyDestination,
            .MemoryClass  = Lumen::RHI::ERHIMemoryClass::DeviceLocal,
            .InitialState = Lumen::RHI::ERHIResourceState::Common,
        };
        LUMEN_EXPECT( CreatedBuffer, Device.CreateBuffer( BufferDesc ) );
        OutBuffers[Index].Emplace( std::move( CreatedBuffer ) );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTSceneGpuUploader::CopyStagedBuffers (
    const Lumen::RHI::FRHIUploadAllocation &InAllocation,
    const Lumen::TArray<Lumen::TOptional<Lumen::TSharedRef<Lumen::RHI::IRHIBuffer>>, Lumen::PathTracing::SceneBufferSlotCount>
        &InBuffers,
    const Lumen::TArray<Lumen::UInt64, Lumen::PathTracing::SceneBufferSlotCount> &InUploadSizes,
    const Lumen::TArray<Lumen::UInt64, Lumen::PathTracing::SceneBufferSlotCount> &InStagingOffsets ) noexcept
{
    /**
     * INFO: The copies are submitted at the queue's next timeline value and waited on, so the staged upload
     *       buffer is only reset (and later freed by the caller) once every copy has completed.
     */

    LUMEN_EXPECT( CommandAllocator, Device.CreateCommandAllocator( Queue.GetType() ) );
    LUMEN_EXPECT( CommandList, Device.CreateCommandList( CommandAllocator ) );
    LUMEN_TRY( CommandList->Begin() );
    for ( Lumen::USize Index = 0ULL; Index < Lumen::PathTracing::SceneBufferSlotCount; ++Index )
    {
        LUMEN_TRY( CommandList->CopyBuffer( InAllocation.Buffer, *InBuffers[Index],
                                            Lumen::RHI::FRHIBufferCopy{ .SourceOffset      = InStagingOffsets[Index],
                                                                        .DestinationOffset = 0ULL,
                                                                        .Size              = InUploadSizes[Index] } ) );
    }
    LUMEN_TRY( CommandList->End() );

    const Lumen::UInt64 LastCompleted = Queue.GetCompletedValue().Value;
    if ( LastCompleted == ~0ULL ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::RHIError,
                                       "Queue completion timeline saturated during scene upload." );
    }

    Lumen::RHI::FRHISubmitDesc Submit;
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
    const Lumen::TArray<FStorageBufferSpec, Lumen::PathTracing::SceneBufferSlotCount> &InSpecs,
    const Lumen::TArray<Lumen::UInt64, Lumen::PathTracing::SceneBufferSlotCount> &InUploadSizes,
    const Lumen::TArray<Lumen::TOptional<Lumen::TSharedRef<Lumen::RHI::IRHIBuffer>>, Lumen::PathTracing::SceneBufferSlotCount>
        &InBuffers ) noexcept
{
    LUMEN_EXPECT( CreatedBindingSet, Device.CreateBindingSet( SceneBindingLayout ) );
    Lumen::TArray<Lumen::RHI::FRHIBindingWrite, Lumen::PathTracing::SceneBufferSlotCount> Writes{};
    for ( Lumen::USize Index = 0ULL; Index < Lumen::PathTracing::SceneBufferSlotCount; ++Index )
    {
        Writes[Index] = Lumen::RHI::FRHIBindingWrite{
            .Slot = InSpecs[Index].Slot,
            .Resource =
                Lumen::RHI::FRHIBufferBinding{ .Buffer = *InBuffers[Index], .Offset = 0ULL, .Size = InUploadSizes[Index] },
        };
    }
    LUMEN_TRY( CreatedBindingSet->Write( { Writes.data(), Writes.size() } ) );
    return CreatedBindingSet;
}

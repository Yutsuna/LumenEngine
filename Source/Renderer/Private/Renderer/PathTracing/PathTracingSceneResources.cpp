/**
 * @file PathTracingSceneResources.cpp
 * @brief Implements scene tracking, flattening extraction and GPU SSBO uploads.
 */

#include <Renderer/PathTracing/PathTracingSceneResources.hpp>

#include <Algo/Any.hpp>
#include <Core/EnumFlags.hpp>
#include <Logging/Logger.hpp>
#include <Maths/Scalar.hpp>
#include <RHI/Bindings/RHIBindingWrite.hpp>
#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHITransition.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Memory/IRHIUploadAllocator.hpp>
#include <RHI/Memory/RHIMemoryClass.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Queue/RHISubmitDesc.hpp>
#include <RHI/Resources/RHIBufferDesc.hpp>
#include <RHI/Utilities/RHICheckedMath.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RendererAssets.hpp>
#include <Renderer/Frame/RenderScopedUploadRange.hpp>
#include <String/StringUtils.hpp>
#include <Templates/Pair.hpp>

#include <cstring>
#include <utility>

/**
 * Private
 */

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogPathTracingSceneResources, "PathTracingSceneResources" );

constexpr Lumen::UInt64 DefaultMaxStorageBufferBytes = 16ULL * 1024ULL * 1024ULL;
constexpr Lumen::UInt64 MinimumDummyBufferBytes      = 16ULL;
constexpr Lumen::UInt64 MaxSceneTrianglesCap         = 1ULL << 24ULL;
constexpr Lumen::Float64 SceneUploadTimeoutSeconds   = 1.0;

/* */

struct FStorageBufferSpec final
{
    Lumen::UInt32 Slot          = 0U;
    const void *Data            = nullptr;
    Lumen::UInt64 ByteSize      = 0ULL;
    const Lumen::AnsiChar *Name = "";
};

/* */

[[nodiscard]] inline Lumen::Bool MeshRecordsEqual ( const Lumen::FRenderMeshRecord &InA,
                                                    const Lumen::FRenderMeshRecord &InB ) noexcept
{
    return InA.ProxyId == InB.ProxyId and InA.GeometryId == InB.GeometryId and InA.MaterialId == InB.MaterialId and
           InA.TransformIndex == InB.TransformIndex and InA.Flags == InB.Flags;
}

/* */

[[nodiscard]] inline Lumen::Bool TransformRecordsEqual ( const Lumen::FRenderTransformRecord &InA,
                                                         const Lumen::FRenderTransformRecord &InB ) noexcept
{
    return InA.ProxyId == InB.ProxyId and InA.Flags == InB.Flags and
           std::memcmp( &InA.WorldTransform, &InB.WorldTransform, sizeof( Lumen::Maths::FMat4x4f ) ) == 0;
}

/* */

template <typename TIdentifier>
[[nodiscard]] Lumen::Bool MarkWarnedOnce ( Lumen::TVector<TIdentifier> &InOutWarned, const TIdentifier &InId ) noexcept
{
    const Lumen::Bool bAlreadyWarned = Lumen::Algo::AnyOf( InOutWarned, [&InId] ( const TIdentifier &InExisting ) noexcept
    {
        return InExisting == InId;
    } );
    if ( bAlreadyWarned )
    {
        return false;
    }
    InOutWarned.push_back( InId );
    return true;
}

/* */

[[nodiscard]] Lumen::UInt32
FindOrAppendMaterialSurface ( Lumen::TVector<Lumen::TPair<Lumen::FRenderMaterialId, Lumen::UInt32>> &InOutMap,
                              Lumen::TVector<Lumen::FSurfaceDesc> &InOutSurfaces,
                              const Lumen::FRenderMaterialAsset &InMaterial ) noexcept
{
    for ( const auto &Entry : InOutMap )
    {
        if ( Entry.first == InMaterial.Id )
        {
            return Entry.second;
        }
    }
    const Lumen::UInt32 SurfaceIndex = static_cast<Lumen::UInt32>( InOutSurfaces.size() );
    InOutSurfaces.push_back( *InMaterial.Surface );
    InOutMap.emplace_back( InMaterial.Id, SurfaceIndex );
    return SurfaceIndex;
}

/* */

[[nodiscard]] Lumen::TArray<FStorageBufferSpec, Lumen::PathTracing::SceneBufferSlotCount>
BuildBufferSpecs ( const Lumen::PathTracing::FPTScene &InScene,
                   const Lumen::TArray<Lumen::UInt32, Lumen::PathTracing::SceneBufferSlotCount> &InSlotOrder ) noexcept
{
    using ESlot = Lumen::PathTracing::EPTSceneBufferSlot;
    return { {
        { .Slot     = InSlotOrder[static_cast<Lumen::USize>( ESlot::Nodes )],
          .Data     = InScene.Nodes.data(),
          .ByteSize = static_cast<Lumen::UInt64>( InScene.Nodes.size() ) * sizeof( Lumen::PathTracing::FPTBvhNode ),
          .Name     = "Nodes" },
        { .Slot     = InSlotOrder[static_cast<Lumen::USize>( ESlot::Triangles )],
          .Data     = InScene.Triangles.data(),
          .ByteSize = static_cast<Lumen::UInt64>( InScene.Triangles.size() ) * sizeof( Lumen::PathTracing::FPTPackedTriangle ),
          .Name     = "Triangles" },
        { .Slot     = InSlotOrder[static_cast<Lumen::USize>( ESlot::Normals )],
          .Data     = InScene.Normals.data(),
          .ByteSize = static_cast<Lumen::UInt64>( InScene.Normals.size() ) * sizeof( Lumen::PathTracing::FPTPackedNormal ),
          .Name     = "Normals" },
        { .Slot     = InSlotOrder[static_cast<Lumen::USize>( ESlot::NormalIndices )],
          .Data     = InScene.NormalIndices.data(),
          .ByteSize = static_cast<Lumen::UInt64>( InScene.NormalIndices.size() ) * sizeof( Lumen::UInt32 ),
          .Name     = "NormalIndices" },
        { .Slot     = InSlotOrder[static_cast<Lumen::USize>( ESlot::Surfaces )],
          .Data     = InScene.Surfaces.data(),
          .ByteSize = static_cast<Lumen::UInt64>( InScene.Surfaces.size() ) * sizeof( Lumen::PathTracing::FPTPackedSurface ),
          .Name     = "Surfaces" },
        { .Slot     = InSlotOrder[static_cast<Lumen::USize>( ESlot::Emissives )],
          .Data     = InScene.Emissives.data(),
          .ByteSize = static_cast<Lumen::UInt64>( InScene.Emissives.size() ) * sizeof( Lumen::PathTracing::FPTPackedEmissive ),
          .Name     = "Emissives" },
    } };
}

/* */

[[nodiscard]] Lumen::TExpected<void, Lumen::FRendererError>
ComputeStagingLayout ( const Lumen::TArray<FStorageBufferSpec, Lumen::PathTracing::SceneBufferSlotCount> &InSpecs,
                       const Lumen::UInt64 InMaxBufferBytes,
                       Lumen::TArray<Lumen::UInt64, Lumen::PathTracing::SceneBufferSlotCount> &OutUploadSizes,
                       Lumen::TArray<Lumen::UInt64, Lumen::PathTracing::SceneBufferSlotCount> &OutStagingOffsets,
                       Lumen::UInt64 &OutTotalStagingBytes ) noexcept
{
    OutTotalStagingBytes = 0ULL;
    for ( Lumen::USize Index = 0ULL; Index < Lumen::PathTracing::SceneBufferSlotCount; ++Index )
    {
        const Lumen::UInt64 UploadBytes = InSpecs[Index].ByteSize > 0ULL ? InSpecs[Index].ByteSize : MinimumDummyBufferBytes;
        if ( UploadBytes > InMaxBufferBytes ) [[unlikely]]
        {
            Lumen::FString Message = "Path tracing storage buffer '";
            Message += InSpecs[Index].Name;
            Message += "' requires ";
            Message += Lumen::ToString( UploadBytes );
            Message += " bytes, exceeding device limit ";
            Message += Lumen::ToString( InMaxBufferBytes );
            Message += '.';
            return Lumen::RendererFailure( Lumen::ERendererError::CapacityExceeded, std::move( Message ) );
        }

        const Lumen::TOptional<Lumen::UInt64> NextTotal = Lumen::RHI::RHICheckedAdd( OutTotalStagingBytes, UploadBytes );
        if ( not NextTotal or *NextTotal > InMaxBufferBytes ) [[unlikely]]
        {
            Lumen::FString Message = "Path tracing scene staging upload exceeds device buffer limit of ";
            Message += Lumen::ToString( InMaxBufferBytes );
            Message += " bytes.";
            return Lumen::RendererFailure( Lumen::ERendererError::CapacityExceeded, std::move( Message ) );
        }

        OutUploadSizes[Index]    = UploadBytes;
        OutStagingOffsets[Index] = OutTotalStagingBytes;
        OutTotalStagingBytes     = *NextTotal;
    }
    return {};
}

} // namespace

/**
 * Public
 */

Lumen::Bool Lumen::PathTracing::FPTSceneChangeTracker::Update ( const TSpan<const FRenderMeshRecord> InMeshes,
                                                                const TSpan<const FRenderTransformRecord> InTransforms,
                                                                const UInt64 InAssetRevision ) noexcept
{
    Bool bChanged = not bHasScene or CachedAssetRevision != InAssetRevision or CachedMeshes.size() != InMeshes.size();

    for ( USize Index = 0ULL; not bChanged and Index < InMeshes.size(); ++Index )
    {
        const USize TransformIndex = InMeshes[Index].TransformIndex;
        bChanged = not MeshRecordsEqual( CachedMeshes[Index], InMeshes[Index] ) or TransformIndex >= InTransforms.size() or
                   not TransformRecordsEqual( CachedMeshTransforms[Index], InTransforms[TransformIndex] );
    }

    if ( not bChanged )
    {
        return false;
    }

    CachedMeshes.assign( InMeshes.begin(), InMeshes.end() );
    CachedMeshTransforms.clear();
    CachedMeshTransforms.reserve( InMeshes.size() );
    for ( const FRenderMeshRecord &Mesh : InMeshes )
    {
        /**
         * INFO: A mesh addressing no transform is cached with an empty record: the rebuild rejects it, and the
         *       next call compares it as changed until the snapshot is repaired.
         */
        CachedMeshTransforms.push_back( Mesh.TransformIndex < InTransforms.size() ? InTransforms[Mesh.TransformIndex]
                                                                                  : FRenderTransformRecord{} );
    }
    CachedAssetRevision = InAssetRevision;
    bHasScene           = true;
    return true;
}

/* */

Lumen::TExpected<Lumen::PathTracing::FPTSceneGpuResources, Lumen::FRendererError>
Lumen::PathTracing::FPTSceneGpuResources::Create ( RHI::IRHIDevice &InDevice,
                                                   TSharedRef<RHI::IRHIBindingLayout> InSceneLayout,
                                                   const TSpan<const UInt32> InBufferSlots ) noexcept
{
    TArray<UInt32, SceneBufferSlotCount> ResolvedSlots{};
    if ( InBufferSlots.empty() )
    {
        for ( USize Index = 0ULL; Index < SceneBufferSlotCount; ++Index )
        {
            ResolvedSlots[Index] = static_cast<UInt32>( Index );
        }
    }
    else
    {
        if ( InBufferSlots.size() != SceneBufferSlotCount ) [[unlikely]]
        {
            return RendererFailure( ERendererError::InvalidDesc,
                                    "Path tracing scene shader slots do not match SceneBufferSlotCount." );
        }
        for ( USize Index = 0ULL; Index < SceneBufferSlotCount; ++Index )
        {
            ResolvedSlots[Index] = InBufferSlots[Index];
        }
    }

    LUMEN_EXPECT( EmptySet, InDevice.CreateBindingSet( InSceneLayout ) );
    return FPTSceneGpuResources( std::move( InSceneLayout ), std::move( EmptySet ), ResolvedSlots );
}

/* */

Lumen::TExpected<Lumen::Bool, Lumen::FRendererError>
Lumen::PathTracing::FPTSceneGpuResources::SyncAndUploadIfNeeded ( RHI::IRHIDevice &InDevice,
                                                                  RHI::IRHIQueue &InQueue,
                                                                  const FRenderFrameInput &InFrame,
                                                                  const FRendererAssets &InAssets ) noexcept
{
    const Bool bSceneChanged =
        ChangeTracker.Update( InFrame.Snapshot.Meshes, InFrame.Snapshot.Transforms, InAssets.GetRevision() );
    if ( not bSceneChanged and Buffers[0ULL].HasValue() )
    {
        return false;
    }

    LUMEN_TRY( RebuildAndUpload( InDevice, InQueue, InFrame, InAssets ) );
    return bSceneChanged;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::PathTracing::FPTSceneGpuResources::RecordBarriersIfNeeded ( RHI::IRHICommandList &InCommandList ) noexcept
{
    if ( not bNeedsBarrier )
    {
        return {};
    }

    TArray<RHI::FRHITransition, SceneBufferSlotCount> Transitions{};
    for ( USize Index = 0ULL; Index < SceneBufferSlotCount; ++Index )
    {
        Transitions[Index] = RHI::FRHIBufferTransition{
            .Buffer           = *Buffers[Index],
            .Before           = RHI::ERHIResourceState::Common,
            .After            = RHI::ERHIResourceState::ShaderResource,
            .SourceQueue      = RHI::ERHIQueueType::Graphics,
            .DestinationQueue = RHI::ERHIQueueType::Graphics,
        };
    }
    LUMEN_TRY( InCommandList.Transition( { Transitions.data(), Transitions.size() } ) );
    bNeedsBarrier = false;
    return {};
}

/**
 * Private
 */

Lumen::PathTracing::FPTSceneGpuResources::FPTSceneGpuResources (
    TSharedRef<RHI::IRHIBindingLayout> InSceneLayout,
    TSharedRef<RHI::IRHIBindingSet> InEmptyBindingSet,
    const TArray<UInt32, SceneBufferSlotCount> &InSlotOrder ) noexcept
    : SceneBindingLayout( std::move( InSceneLayout ) ), BindingSet( std::move( InEmptyBindingSet ) ), SlotOrder( InSlotOrder )
{
    /* */
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::PathTracing::FPTSceneGpuResources::RebuildAndUpload ( RHI::IRHIDevice &InDevice,
                                                             RHI::IRHIQueue &InQueue,
                                                             const FRenderFrameInput &InFrame,
                                                             const FRendererAssets &InAssets ) noexcept
{
    WarnedMissingGeometries.clear();
    WarnedFallbackMaterials.clear();

    TVector<FSurfaceDesc> Surfaces;
    Surfaces.push_back( FSurfaceDesc{} );
    TVector<TPair<FRenderMaterialId, UInt32>> SurfaceIndices;
    TVector<FPTMeshInstance> Instances;

    for ( const FRenderProxyEntry &Proxy : InAssets.GetEntries() )
    {
        if ( not HasAnyFlags( Proxy.Flags, ERenderMeshFlags::Visible ) )
        {
            continue;
        }
        const TOptional<FRenderTransformRecord> Transform = InFrame.Snapshot.GetTransform( Proxy.TransformIndex );
        if ( not Transform or Transform->ProxyId != Proxy.ProxyId ) [[unlikely]]
        {
            return RendererFailure( ERendererError::GraphFailed, "A visible proxy has no transform in the current snapshot." );
        }
        if ( not HasAnyFlags( Transform->Flags, ERenderTransformFlags::Visible ) )
        {
            continue;
        }

        const FRenderGeometryAsset *Asset = InAssets.FindAsset( Proxy.GeometryId );
        if ( Asset == nullptr or Asset->Positions.empty() or Asset->Indices.empty() ) [[unlikely]]
        {
            if ( MarkWarnedOnce( WarnedMissingGeometries, Proxy.GeometryId ) )
            {
                LUMEN_LOG_WARNING( LogPathTracingSceneResources,
                                   "Visible proxy references missing or unretained geometry {}: skipped by path tracer.",
                                   ToString( Proxy.GeometryId.GetValue() ) );
            }
            continue;
        }

        UInt32 SurfaceIndex                  = 0U;
        const FRenderMaterialAsset *Material = InAssets.FindMaterial( Proxy.MaterialId );
        if ( Material != nullptr and Material->Surface.HasValue() )
        {
            SurfaceIndex = FindOrAppendMaterialSurface( SurfaceIndices, Surfaces, *Material );
        }
        else if ( MarkWarnedOnce( WarnedFallbackMaterials, Proxy.MaterialId ) )
        {
            LUMEN_LOG_WARNING( LogPathTracingSceneResources,
                               "Visible proxy material {} has no surface description; default dielectric surface used.",
                               ToString( Proxy.MaterialId.GetValue() ) );
        }

        Instances.push_back( FPTMeshInstance{
            .GeometryId   = Asset->Id,
            .Positions    = { Asset->Positions.data(), Asset->Positions.size() },
            .Normals      = { Asset->Normals.data(), Asset->Normals.size() },
            .Indices      = { Asset->Indices.data(), Asset->Indices.size() },
            .SurfaceIndex = SurfaceIndex,
            .World        = Transform->WorldTransform,
        } );
    }

    const UInt64 ReportedLimit     = InDevice.GetLimits().MaxBufferSize;
    const UInt64 MaxBufferBytes    = ReportedLimit > 0ULL ? ReportedLimit : DefaultMaxStorageBufferBytes;
    const UInt64 MaxTrianglesBound = Maths::Max( 1ULL, MaxBufferBytes / static_cast<UInt64>( sizeof( FPTPackedTriangle ) ) );
    const UInt32 MaxTriangles      = static_cast<UInt32>( Maths::Min( MaxTrianglesBound, MaxSceneTrianglesCap ) );

    const FPTBuildOptions Options{ .MaxTriangles = MaxTriangles };
    LUMEN_EXPECT( BuiltScene, FPTSceneBuilder::Build( { Instances.data(), Instances.size() },
                                                      { Surfaces.data(), Surfaces.size() }, Options ) );

    return UploadSceneBuffers( InDevice, InQueue, BuiltScene );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::PathTracing::FPTSceneGpuResources::UploadSceneBuffers (
    RHI::IRHIDevice &InDevice, RHI::IRHIQueue &InQueue, const FPTScene &InScene ) noexcept
{
    static constexpr Byte DummyZero[MinimumDummyBufferBytes]{};

    const TArray<FStorageBufferSpec, SceneBufferSlotCount> Specs = BuildBufferSpecs( InScene, SlotOrder );
    const UInt64 ReportedLimit                                   = InDevice.GetLimits().MaxBufferSize;
    const UInt64 MaxBufferBytes = ReportedLimit > 0ULL ? ReportedLimit : DefaultMaxStorageBufferBytes;

    TArray<UInt64, SceneBufferSlotCount> UploadSizes{};
    TArray<UInt64, SceneBufferSlotCount> StagingOffsets{};
    UInt64 TotalStagingBytes = 0ULL;
    LUMEN_TRY( ComputeStagingLayout( Specs, MaxBufferBytes, UploadSizes, StagingOffsets, TotalStagingBytes ) );

    LUMEN_EXPECT( UploadAllocator, InDevice.CreateUploadAllocator( TotalStagingBytes ) );
    LUMEN_EXPECT( Staging, UploadAllocator->Allocate( RHI::FRHIAllocationDesc{
                               .Size        = TotalStagingBytes,
                               .Alignment   = 16ULL,
                               .MemoryClass = RHI::ERHIMemoryClass::Upload,
                           } ) );

    FScopedUploadRange UploadRange( UploadAllocator, std::move( Staging ) );
    const RHI::FRHIUploadAllocation &Allocation = UploadRange.GetAllocation();

    TArray<TOptional<TSharedRef<RHI::IRHIBuffer>>, SceneBufferSlotCount> NewBuffers{};
    for ( USize Index = 0ULL; Index < SceneBufferSlotCount; ++Index )
    {
        const void *SourceBytes = Specs[Index].ByteSize > 0ULL ? Specs[Index].Data : static_cast<const void *>( DummyZero );
        std::memcpy( Allocation.MappedData.data() + static_cast<USize>( StagingOffsets[Index] ), SourceBytes,
                     static_cast<USize>( UploadSizes[Index] ) );

        const RHI::FRHIBufferDesc BufferDesc{
            .Size         = UploadSizes[Index],
            .Usage        = RHI::ERHIResourceUsage::ShaderResource | RHI::ERHIResourceUsage::CopyDestination,
            .MemoryClass  = RHI::ERHIMemoryClass::DeviceLocal,
            .InitialState = RHI::ERHIResourceState::Common,
        };
        LUMEN_EXPECT( CreatedBuffer, InDevice.CreateBuffer( BufferDesc ) );
        NewBuffers[Index].Emplace( std::move( CreatedBuffer ) );
    }

    LUMEN_EXPECT( CommandAllocator, InDevice.CreateCommandAllocator( InQueue.GetType() ) );
    LUMEN_EXPECT( CommandList, InDevice.CreateCommandList( CommandAllocator ) );
    LUMEN_TRY( CommandList->Begin() );
    for ( USize Index = 0ULL; Index < SceneBufferSlotCount; ++Index )
    {
        LUMEN_TRY( CommandList->CopyBuffer( Allocation.Buffer, *NewBuffers[Index],
                                            RHI::FRHIBufferCopy{ .SourceOffset      = StagingOffsets[Index],
                                                                 .DestinationOffset = 0ULL,
                                                                 .Size              = UploadSizes[Index] } ) );
    }
    LUMEN_TRY( CommandList->End() );

    const UInt64 LastCompleted = InQueue.GetCompletedValue().Value;
    if ( LastCompleted == ~0ULL ) [[unlikely]]
    {
        return RendererFailure( ERendererError::RHIError, "Queue completion timeline saturated during scene upload." );
    }

    RHI::FRHISubmitDesc Submit;
    Submit.CommandLists.push_back( CommandList );
    Submit.Completion = { LastCompleted + 1ULL };
    LUMEN_TRY( InQueue.Submit( Submit ) );
    LUMEN_TRY( InQueue.Wait( Submit.Completion, SceneUploadTimeoutSeconds ) );
    LUMEN_TRY( CommandAllocator->Reset( InQueue.GetCompletedValue() ) );
    UploadRange.Free();

    LUMEN_EXPECT( CreatedBindingSet, InDevice.CreateBindingSet( SceneBindingLayout ) );
    TArray<RHI::FRHIBindingWrite, SceneBufferSlotCount> Writes{};
    for ( USize Index = 0ULL; Index < SceneBufferSlotCount; ++Index )
    {
        Writes[Index] = RHI::FRHIBindingWrite{
            .Slot     = Specs[Index].Slot,
            .Resource = RHI::FRHIBufferBinding{ .Buffer = *NewBuffers[Index], .Offset = 0ULL, .Size = UploadSizes[Index] },
        };
    }
    LUMEN_TRY( CreatedBindingSet->Write( { Writes.data(), Writes.size() } ) );

    Buffers    = std::move( NewBuffers );
    BindingSet = std::move( CreatedBindingSet );
    Counts     = FPTSceneCounts{
        .NodeCount     = static_cast<UInt32>( InScene.Nodes.size() ),
        .TriangleCount = static_cast<UInt32>( InScene.Triangles.size() ),
        .SurfaceCount  = static_cast<UInt32>( InScene.Surfaces.size() ),
        .EmissiveCount = static_cast<UInt32>( InScene.Emissives.size() ),
        .EmissivePower = InScene.EmissivePower,
    };
    bNeedsBarrier = true;
    return {};
}

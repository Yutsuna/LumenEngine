/**
 * @file PathTracingSceneResources.cpp
 * @brief Implements the scene GPU resources facade: slot resolution, change gating and rebuild orchestration.
 */

#include <Renderer/PathTracing/Scene/PathTracingSceneResources.hpp>

#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHITransition.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RendererAssets.hpp>
#include <Renderer/PathTracing/Scene/PathTracingSceneExtractor.hpp>
#include <Renderer/PathTracing/Scene/PathTracingSceneGpuUploader.hpp>

#include <utility>

/**
 * Private
 */

namespace
{

constexpr Lumen::UInt64 DefaultMaxStorageBufferBytes = 16ULL * 1024ULL * 1024ULL;

/* */

Lumen::UInt64 ResolveMaxStorageBufferBytes ( const Lumen::RHI::IRHIDevice &InDevice ) noexcept
{
    const Lumen::UInt64 ReportedLimit = InDevice.GetLimits().MaxBufferSize;
    return ReportedLimit > 0ULL ? ReportedLimit : DefaultMaxStorageBufferBytes;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
ResolveSlotOrder ( const Lumen::TSpan<const Lumen::UInt32> InBufferSlots,
                   Lumen::TArray<Lumen::UInt32, Lumen::PathTracing::SceneBufferSlotCount> &OutResolvedSlots ) noexcept
{
    /**
     * INFO: An empty slot list means the canonical slot order: slot i is bound at shader slot i. An explicit
     *       list must name exactly one shader slot per scene buffer.
     */

    if ( InBufferSlots.empty() )
    {
        for ( Lumen::USize Index = 0ULL; Index < Lumen::PathTracing::SceneBufferSlotCount; ++Index )
        {
            OutResolvedSlots[Index] = static_cast<Lumen::UInt32>( Index );
        }
        return {};
    }
    if ( InBufferSlots.size() != Lumen::PathTracing::SceneBufferSlotCount ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                       "Path tracing scene shader slots do not match SceneBufferSlotCount." );
    }
    for ( Lumen::USize Index = 0ULL; Index < Lumen::PathTracing::SceneBufferSlotCount; ++Index )
    {
        OutResolvedSlots[Index] = InBufferSlots[Index];
    }
    return {};
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::PathTracing::FPTSceneGpuResources, Lumen::FRendererError>
Lumen::PathTracing::FPTSceneGpuResources::Create ( Lumen::RHI::IRHIDevice &InDevice,
                                                   Lumen::TSharedRef<Lumen::RHI::IRHIBindingLayout> InSceneLayout,
                                                   const Lumen::TSpan<const Lumen::UInt32> InBufferSlots ) noexcept
{
    TArray<UInt32, SceneBufferSlotCount> ResolvedSlots{};
    LUMEN_TRY( ResolveSlotOrder( InBufferSlots, ResolvedSlots ) );

    LUMEN_EXPECT( EmptySet, InDevice.CreateBindingSet( InSceneLayout ) );
    return FPTSceneGpuResources( std::move( InSceneLayout ), std::move( EmptySet ), ResolvedSlots );
}

/* */

Lumen::TExpected<Lumen::Bool, Lumen::FRendererError>
Lumen::PathTracing::FPTSceneGpuResources::SyncAndUploadIfNeeded ( Lumen::RHI::IRHIDevice &InDevice,
                                                                  Lumen::RHI::IRHIQueue &InQueue,
                                                                  const Lumen::FRenderFrameInput &InFrame,
                                                                  const Lumen::FRendererAssets &InAssets ) noexcept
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
Lumen::PathTracing::FPTSceneGpuResources::RecordBarriersIfNeeded ( Lumen::RHI::IRHICommandList &InCommandList ) noexcept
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
    Lumen::TSharedRef<Lumen::RHI::IRHIBindingLayout> InSceneLayout,
    Lumen::TSharedRef<Lumen::RHI::IRHIBindingSet> InEmptyBindingSet,
    const Lumen::TArray<Lumen::UInt32, Lumen::PathTracing::SceneBufferSlotCount> &InSlotOrder ) noexcept
    : SceneBindingLayout( std::move( InSceneLayout ) ), BindingSet( std::move( InEmptyBindingSet ) ), SlotOrder( InSlotOrder )
{
    /* */
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::PathTracing::FPTSceneGpuResources::RebuildAndUpload ( Lumen::RHI::IRHIDevice &InDevice,
                                                             Lumen::RHI::IRHIQueue &InQueue,
                                                             const Lumen::FRenderFrameInput &InFrame,
                                                             const Lumen::FRendererAssets &InAssets ) noexcept
{
    /**
     * INFO: The device buffer limit is resolved once per rebuild: the extractor derives its triangle cap
     *       from it and the uploader validates its staging total against it, so the build capacity and the
     *       upload capacity always agree. The previous buffers stay published until the upload succeeds.
     */

    const UInt64 MaxBufferBytes = ResolveMaxStorageBufferBytes( InDevice );

    FPTSceneExtractor Extractor = { InFrame, InAssets, MaxBufferBytes, WarnedMissingGeometries, WarnedFallbackMaterials };
    LUMEN_EXPECT( BuiltScene, Extractor.Extract() );

    FPTSceneGpuUploader Uploader = { InDevice, InQueue, SceneBindingLayout, SlotOrder, MaxBufferBytes, BuiltScene };
    LUMEN_EXPECT( Uploaded, Uploader.Upload() );

    Buffers       = std::move( Uploaded.Buffers );
    BindingSet    = std::move( Uploaded.BindingSet );
    Counts        = Uploaded.Counts;
    bNeedsBarrier = true;
    return {};
}

/**
 * @file RendererSession.cpp
 * @brief Implements the renderer composition root and control plane.
 */

#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Types/RHICapabilities.hpp>

#include <HAL/LockGuard.hpp>
#include <Logging/Logger.hpp>

#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Execution/RendererSession.hpp>
#include <Rendering/RenderSnapshotStream.hpp>

#include <Templates/Unexpected.hpp>

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogRendererSession, "RendererSession" );

} // namespace

/**
 * Public
 */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRendererSession::Start ( const FRendererDesc &InDesc ) noexcept
{
    if ( Executor.IsRunning() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::AlreadyRunning, "Renderer is already running." );
    }

    /**
     * INFO: Validate all required inputs and capacities before selecting a backend.
     */

    if ( InDesc.SnapshotStream == nullptr or not InDesc.Extent.IsValid() or InDesc.CommandCapacity == 0ULL or
         InDesc.ProxyCapacity == 0ULL or InDesc.AssetCapacity == 0ULL ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc,
                                "Renderer desc requires a snapshot stream, a valid extent and non-zero capacities." );
    }

    /**
     * INFO: The shading technique and integrator budget are session-wide and immutable. Start is
     *       the renderer frontier: neither the technique enum nor the budget is trusted from Runtime.
     */

    switch ( InDesc.Technique )
    {
    case ERenderTechnique::Raster:
    case ERenderTechnique::PathTracing:
        break;
    default:
        return RendererFailure( ERendererError::InvalidDesc, "Renderer technique is not a defined ERenderTechnique value." );
    }
    LUMEN_TRY( InDesc.PathTracing.Validate() );

    /**
     * INFO: Convert the public extent to the RHI extent and select a compatible backend.
     */

    const RHI::FRHIExtent3D Extent = { InDesc.Extent.Width, InDesc.Extent.Height, InDesc.Extent.Depth };
    LUMEN_EXPECT( Selected, SelectRenderBackend( InDesc, Extent, InjectedDevice ) );

    /**
     * INFO: Store the selected backend and require dynamic rendering support.
     */

    Backend = std::move( Selected );
    if ( not( *Backend.Device )->GetCapabilities().Supports( RHI::ERHICapabilityFlags::DynamicRendering ) ) [[unlikely]]
    {
        return RendererFailure( ERendererError::CapabilityUnsupported, "Device does not support dynamic rendering." );
    }

    /**
     * INFO: Create the feature host and retain the snapshot stream for render requests.
     */

    const TSharedRef<RHI::IRHIDevice> Device = *Backend.Device;
    FeatureHost    = MakeShared<FRenderFeatureHost>( Device, Backend.bSoftwareAdapter, Backend.AdapterName );
    SnapshotStream = InDesc.SnapshotStream;

    /**
     * INFO: Snapshot control-time environment and test override before creating frame resources.
     */

    TOptional<Maths::FVec3f> InitialSkyOverride;
    Assets.Reset( InDesc.ProxyCapacity, InDesc.AssetCapacity, InDesc.Technique == ERenderTechnique::PathTracing );
    {
        const HAL::TLockGuard<HAL::FPlatformMutex> LockGuard{ AssetMutex };
        AssetInbox.clear();
        AssetFailures.clear();
        if ( PendingEnvironment )
        {
            LUMEN_TRY( PendingEnvironment->Validate() );
            RenderEnvironment = *PendingEnvironment;
        }
        InitialSkyOverride = PendingSkyOverrideForTest;
    }

    /**
     * INFO: Create frame resources, preferring an injected swapchain when available.
     */

    const TSharedPtr<RHI::IRHISwapchain> Swapchain = InjectedSwapchain.IsValid() ? InjectedSwapchain : Backend.Swapchain;
    LUMEN_EXPECT( FrameResources, CreateRenderFrameResources( *Device, InDesc, Extent, Swapchain, InitialSkyOverride ) );
    Resources.Emplace( std::move( FrameResources ) );

    LUMEN_TRY( Assets.UploadPending( *Device, Resources->Channel.GetQueue() ) );
    LUMEN_TRY( Assets.ActivatePendingMaterials() );
    Resources->Channel.SyncTimeline();

    if ( InDesc.Feature )
    {
        LUMEN_TRY( InDesc.Feature->Initialize( *FeatureHost, InDesc.Extent ) );
    }
    Loop.Emplace( *Resources, Assets, *FeatureHost, InDesc.Feature, *SnapshotStream, *Device, RenderEnvironment );

    /**
     * INFO: Start the executor with the configured command capacity and initial extent.
     */

    const TExpected<void, ERenderExecutorError> Started =
        Executor.Start( FRenderExecutorDesc{ .CommandCapacity = InDesc.CommandCapacity, .InitialExtent = InDesc.Extent }, *this );
    LUMEN_TRY( Started );
    bStarted = true;
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRendererSession::RequestRender ( const UInt64 InFrameIndex ) noexcept
{
    if ( not Executor.IsRunning() or SnapshotStream == nullptr ) [[unlikely]]
    {
        return RendererFailure( ERendererError::NotRunning, "Renderer is not running." );
    }

    const FRenderFrameRequest Request{
        .FrameIndex       = InFrameIndex,
        .SnapshotSequence = SnapshotStream->GetLastPublishedSequence(),
    };

    const TExpected<void, ERenderExecutorError> Result = Executor.Enqueue( FRenderCommand::MakeRender( Request ) );
    LUMEN_TRY( Result );
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRendererSession::RequestResize ( const FRenderExtent3D &InExtent ) noexcept
{
    if ( not InExtent.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Invalid extent." );
    }
    if ( not Executor.IsRunning() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::NotRunning, "Renderer is not running." );
    }

    /**
     * INFO: Record the latest extent before enqueueing: queued commands coalesce onto it when drained,
     *       so a burst of intermediate extents (e.g. a maximize animation) rebuilds once, at the final size.
     */
    {
        const HAL::TLockGuard<HAL::FPlatformMutex> LockGuard{ ResizeMutex };
        PendingResizeExtent.Emplace( InExtent );
    }

    const TExpected<void, ERenderExecutorError> Result = Executor.Enqueue( FRenderCommand::MakeResize( InExtent ) );
    LUMEN_TRY( Result );
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererSession::RequestEnvironmentUpdate ( const FRenderEnvironment &InEnvironment ) noexcept
{
    LUMEN_TRY( InEnvironment.Validate() );

    if ( Executor.IsRunning() )
    {
        FAssetInboxItem Item;
        Item.Kind        = EAssetInboxKind::EnvironmentUpdate;
        Item.Environment = InEnvironment;
        return PublishAssetItem( std::move( Item ) );
    }
    if ( bStarted ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidState,
                                "Environment updates require a running renderer once the session has started." );
    }

    const HAL::TLockGuard<HAL::FPlatformMutex> LockGuard{ AssetMutex };
    PendingEnvironment.Emplace( InEnvironment );
    return {};
}

/* */

void Lumen::FRendererSession::RequestStop () noexcept
{
    if ( Executor.IsRunning() )
    {
        /**
         * INFO: A saturated queue can reject the marker; RequestStop still drains what was accepted.
         */
        static_cast<void>( Executor.Enqueue( FRenderCommand::MakeSimple( ERenderCommandType::Shutdown ) ) );
    }
    Executor.RequestStop();
}

/* */

void Lumen::FRendererSession::Join () noexcept
{
    Executor.Join();
}

/* */

void Lumen::FRendererSession::SwapStatusBuffers () noexcept
{
    Executor.SwapStatusBuffers();
}

/* */

void Lumen::FRendererSession::HandleRenderCommand ( const FRenderCommand &InCommand, FRenderFrameStatus &InOutStatus ) noexcept
{
    /**
     * INFO: Dynamic asset operations drain before the command itself, whatever its type:
     *       a create enqueued before a frame is uploaded before that frame records, and a
     *       release enqueued before a frame is erased before it records.
     */

    DrainAssetInbox();

    switch ( InCommand.Type )
    {
    case ERenderCommandType::RenderLatest:
        Loop->Render( InCommand.Frame, InOutStatus );
        break;
    case ERenderCommandType::Resize:
    {
        /**
         * INFO: Drain the latest requested extent: superseded commands queued behind a newer request
         *       re-apply LastResizeExtent and dedup-hit in the loop instead of rebuilding at stale sizes.
         */
        FRenderExtent3D AppliedExtent = InCommand.Extent;
        {
            const HAL::TLockGuard<HAL::FPlatformMutex> LockGuard{ ResizeMutex };
            if ( PendingResizeExtent )
            {
                AppliedExtent = *PendingResizeExtent;
                PendingResizeExtent.Reset();
            }
            else if ( LastResizeExtent )
            {
                AppliedExtent = *LastResizeExtent;
            }
            LastResizeExtent.Emplace( AppliedExtent );
        }
        if ( AppliedExtent != InCommand.Extent )
        {
            LUMEN_LOG_WARNING( LogRendererSession,
                               "Resize to {}x{} superseded by {}x{}: intermediate extent dropped (coalesced).",
                               InCommand.Extent.Width, InCommand.Extent.Height, AppliedExtent.Width, AppliedExtent.Height );
        }
        Loop->Resize( AppliedExtent, InOutStatus );
        break;
    }
    case ERenderCommandType::AssetsChanged:
        break;
    case ERenderCommandType::Shutdown:
        Loop->Shutdown( InOutStatus );
        break;
    case ERenderCommandType::RecreateDevice:
        InOutStatus.Result = ERenderFrameResult::InvalidState;
        break;
    }

    if ( Loop )
    {
        Executor.SetLastError( Loop->TakeLastError() );
    }
}

/* */

Lumen::Bool Lumen::FRendererSession::IsRunning () const noexcept
{
    return Executor.IsRunning();
}

/* */

const Lumen::FString &Lumen::FRendererSession::GetDeviceName () const noexcept
{
    return Backend.AdapterName;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererSession::RegisterGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept
{
    if ( Executor.IsRunning() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Geometry must be registered before the renderer starts." );
    }
    return Assets.RegisterGeometry( InDesc );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererSession::RegisterMaterial ( const FRenderMaterialAssetDesc &InDesc ) noexcept
{
    if ( Executor.IsRunning() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Materials must be registered before the renderer starts." );
    }
    return Assets.RegisterPendingMaterial( InDesc );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererSession::RequestCreateGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept
{
    if ( not InDesc.Id.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Dynamic geometry creation requires a valid geometry id." );
    }
    LUMEN_TRY( ValidateRenderGeometry(
        { .Positions = InDesc.Positions, .Colors = InDesc.Colors, .Normals = InDesc.Normals, .Indices = InDesc.Indices } ) );

    FAssetInboxItem Item;
    Item.Kind       = EAssetInboxKind::CreateGeometry;
    Item.GeometryId = InDesc.Id;
    Item.Positions.assign( InDesc.Positions.begin(), InDesc.Positions.end() );
    if ( not InDesc.Colors.empty() )
    {
        Item.Colors.assign( InDesc.Colors.begin(), InDesc.Colors.end() );
    }
    if ( not InDesc.Normals.empty() )
    {
        Item.Normals.assign( InDesc.Normals.begin(), InDesc.Normals.end() );
    }
    Item.Indices.assign( InDesc.Indices.begin(), InDesc.Indices.end() );
    return PublishAssetItem( std::move( Item ) );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererSession::RequestCreateMaterial ( const FRenderMaterialAssetDesc &InDesc ) noexcept
{
    /**
     * INFO: Identity, strict shader/surface XOR and surface ranges are programming-error checks
     *       answered synchronously; culling definition, duplicates and capacity are registry
     *       decisions diagnosed on the render thread through DrainAssetFailures.
     */

    if ( not InDesc.Id.IsValid() or InDesc.Shaders.IsValid() == InDesc.Surface.HasValue() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc,
                                "Dynamic material creation requires a valid id and exactly one of a shader set or a surface." );
    }
    if ( InDesc.Surface )
    {
        LUMEN_TRY( InDesc.Surface->Validate() );
    }

    FAssetInboxItem Item;
    Item.Kind       = EAssetInboxKind::CreateMaterial;
    Item.MaterialId = InDesc.Id;
    Item.Shaders    = InDesc.Shaders;
    Item.Surface    = InDesc.Surface;
    Item.Cull       = InDesc.Cull;
    return PublishAssetItem( std::move( Item ) );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererSession::RequestReleaseGeometry ( const FRenderGeometryId InId ) noexcept
{
    if ( not InId.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Dynamic geometry release requires a valid geometry id." );
    }

    FAssetInboxItem Item;
    Item.Kind       = EAssetInboxKind::ReleaseGeometry;
    Item.GeometryId = InId;
    return PublishAssetItem( std::move( Item ) );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererSession::RequestReleaseMaterial ( const FRenderMaterialId InId ) noexcept
{
    if ( not InId.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Dynamic material release requires a valid material id." );
    }

    FAssetInboxItem Item;
    Item.Kind       = EAssetInboxKind::ReleaseMaterial;
    Item.MaterialId = InId;
    return PublishAssetItem( std::move( Item ) );
}

/* */

Lumen::TVector<Lumen::FRenderAssetFailure> Lumen::FRendererSession::DrainAssetFailures () noexcept
{
    const HAL::TLockGuard<HAL::FPlatformMutex> LockGuard{ AssetMutex };
    TVector<FRenderAssetFailure> Failures;
    Failures.swap( AssetFailures );
    return Failures;
}

/* */

Lumen::TOptional<Lumen::TSpan<const Lumen::Byte>> Lumen::FRendererSession::GetReadbackData () const noexcept
{
    return Resources and Resources->Readback ? Resources->Readback->GetData() : TOptional<TSpan<const Byte>>{};
}

/* */

const Lumen::FRenderFrameStatus &Lumen::FRendererSession::GetStatus () const noexcept
{
    return Executor.GetStatus();
}

/* */

const Lumen::TOptional<Lumen::FRendererError> &Lumen::FRendererSession::GetLastError () const noexcept
{
    return Executor.GetLastError();
}

/**
 * Private
 */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRendererSession::PublishAssetItem ( FAssetInboxItem InItem ) noexcept
{
    if ( not Executor.IsRunning() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::NotRunning, "Dynamic asset requests require a running renderer." );
    }

    /**
     * INFO: The item stays in the inbox until the render thread drains it; the executor marker
     *       is only a wake-up hint. Enqueue is non-blocking and a full queue rejects (and loses)
     *       the marker without retry, so QueueFull must never drop or roll back the item: any
     *       later accepted command drains the inbox at its head. Only NotRunning rolls back,
     *       because no later command can ever arrive. The mutex is held across push+enqueue so
     *       the recorded index stays exact; the render thread never holds AssetMutex while
     *       touching the executor, so the lock order cannot invert.
     */

    const HAL::TLockGuard<HAL::FPlatformMutex> LockGuard{ AssetMutex };
    const USize ItemIndex = AssetInbox.size();
    AssetInbox.push_back( std::move( InItem ) );

    const TExpected<void, ERenderExecutorError> Enqueued =
        Executor.Enqueue( FRenderCommand::MakeSimple( ERenderCommandType::AssetsChanged ) );
    if ( not Enqueued and Enqueued.Error() == ERenderExecutorError::NotRunning ) [[unlikely]]
    {
        AssetInbox.erase( AssetInbox.begin() + static_cast<ISize>( ItemIndex ) );
        return RendererFailure( ERendererError::ExecutorFailed,
                                "Renderer executor stopped before the asset request was queued." );
    }
    return {};
}

/* */

void Lumen::FRendererSession::DrainAssetInbox () noexcept
{
    /**
     * INFO: Swap the queue out under the mutex, then process without holding it: uploads submit
     *       to the device and must never block control-thread producers. Runs at the head of
     *       every dequeued command, so progress needs only one later accepted command.
     */

    TVector<FAssetInboxItem> Items;
    {
        const HAL::TLockGuard<HAL::FPlatformMutex> LockGuard{ AssetMutex };
        Items.swap( AssetInbox );
    }
    if ( Items.empty() ) [[unlikely]]
    {
        return;
    }
    if ( not Backend.Device or not Resources )
    {
        const HAL::TLockGuard<HAL::FPlatformMutex> LockGuard{ AssetMutex };
        AssetInbox.insert( AssetInbox.begin(), std::make_move_iterator( Items.begin() ), std::make_move_iterator( Items.end() ) );
        return;
    }

    RHI::IRHIDevice &Device  = **Backend.Device;
    RHI::IRHIQueue &Queue    = Resources->Channel.GetQueue();
    const auto RecordFailure = [this] ( const FRenderAssetFailure &InFailure ) noexcept
    {
        const HAL::TLockGuard<HAL::FPlatformMutex> LockGuard{ AssetMutex };
        AssetFailures.push_back( InFailure );
    };

    for ( FAssetInboxItem &Item : Items )
    {
        switch ( Item.Kind )
        {
        case EAssetInboxKind::CreateGeometry:
        {
            const FRenderGeometryAssetDesc Desc{
                .Id        = Item.GeometryId,
                .Positions = { Item.Positions.data(), Item.Positions.size() },
                .Colors    = { Item.Colors.data(), Item.Colors.size() },
                .Normals   = { Item.Normals.data(), Item.Normals.size() },
                .Indices   = { Item.Indices.data(), Item.Indices.size() },
            };
            const TExpected<void, FRendererError> Uploaded = Assets.UploadGeometryNow( Device, Queue, Desc );
            if ( not Uploaded ) [[unlikely]]
            {
                RecordFailure( FRenderAssetFailure{ .Kind    = ERenderAssetKind::Geometry,
                                                    .Id      = Item.GeometryId.GetValue(),
                                                    .Message = std::move( Uploaded ).Error().Message } );
            }
            break;
        }
        case EAssetInboxKind::CreateMaterial:
        {
            const FRenderMaterialAssetDesc Desc{
                .Id = Item.MaterialId, .Shaders = Item.Shaders, .Surface = Item.Surface, .Cull = Item.Cull };
            const TExpected<void, FRendererError> Registered = Assets.RegisterMaterial( Desc );
            if ( not Registered ) [[unlikely]]
            {
                RecordFailure( FRenderAssetFailure{ .Kind    = ERenderAssetKind::Material,
                                                    .Id      = Item.MaterialId.GetValue(),
                                                    .Message = std::move( Registered ).Error().Message } );
            }
            break;
        }
        case EAssetInboxKind::ReleaseGeometry:
            static_cast<void>( Assets.ReleaseGeometry( Item.GeometryId ) );
            break;
        case EAssetInboxKind::ReleaseMaterial:
            static_cast<void>( Assets.ReleaseMaterial( Item.MaterialId ) );
            break;
        case EAssetInboxKind::EnvironmentUpdate:
            RenderEnvironment = Item.Environment;
            break;
        case EAssetInboxKind::TestSkyOverride:
            if ( Loop )
            {
                Loop->SetPathTracingSkyOverrideForTest( Item.SkyOverride );
            }
            break;
        }
    }

    /**
     * INFO: The pipeline cache lives in the forward pass; the drain is its eviction trigger.
     *       Same (render) thread on both sides, so this is plain wiring, no synchronization.
     */

    if ( Loop )
    {
        Loop->EvictUnusedPipelines();
    }
}

/* */

void Lumen::FRendererSession::SetUniformSkyOverrideForTest ( const TOptional<Maths::FVec3f> &InRadiance ) noexcept
{
    if ( Executor.IsRunning() )
    {
        FAssetInboxItem Item;
        Item.Kind        = EAssetInboxKind::TestSkyOverride;
        Item.SkyOverride = InRadiance;
        static_cast<void>( PublishAssetItem( std::move( Item ) ) );
        return;
    }

    const HAL::TLockGuard<HAL::FPlatformMutex> LockGuard{ AssetMutex };
    PendingSkyOverrideForTest = InRadiance;
}

/* */

Lumen::FRendererSession &Lumen::FRendererInternalAccess::Get ( FRenderer &InRenderer ) noexcept
{
    return *InRenderer.Session;
}

/* */

void Lumen::FRendererInternalAccess::SetInjectedDevice ( FRenderer &InRenderer,
                                                         TSharedRef<RHI::IRHIDevice> InDevice,
                                                         TSharedPtr<RHI::IRHISwapchain> InSwapchain ) noexcept
{
    InRenderer.Session->InjectedDevice.Emplace( std::move( InDevice ) );
    InRenderer.Session->InjectedSwapchain = std::move( InSwapchain );
}

/* */

Lumen::USize Lumen::FRendererInternalAccess::GetPipelineCacheSize ( FRenderer &InRenderer ) noexcept
{
    FRendererSession &Session = Get( InRenderer );
    return Session.Loop ? Session.Loop->GetPipelineCacheSize() : 0ULL;
}

/* */

void Lumen::FRendererInternalAccess::SetUniformSkyOverrideForTest ( FRenderer &InRenderer,
                                                                    const TOptional<Maths::FVec3f> &InRadiance ) noexcept
{
    Get( InRenderer ).SetUniformSkyOverrideForTest( InRadiance );
}

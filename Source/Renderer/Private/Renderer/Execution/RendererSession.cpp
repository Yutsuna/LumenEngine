/**
 * @file RendererSession.cpp
 * @brief Implements the renderer composition root and control plane.
 */

#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Types/RHICapabilities.hpp>

#include <HAL/LockGuard.hpp>
#include <Logging/Logger.hpp>
#include <Maths/Scalar.hpp>
#include <Meta/Reflection.hpp>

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
     * INFO: Start is the renderer frontier: neither the technique enum nor the settings are trusted from Runtime.
     */

    switch ( InDesc.Technique )
    {
    case ERenderTechnique::Raster:
    case ERenderTechnique::PathTracing:
        break;
    default:
        return RendererFailure( ERendererError::InvalidDesc, "Renderer technique is not a defined ERenderTechnique value." );
    }
    LUMEN_TRY( InDesc.Settings.Validate() );

    /**
     * INFO: The allowed set always contains the starting technique. Allowing path tracing is a Start-time
     *       promise (shaders present, CPU geometry retained), so a later switch cannot fail for a missing
     *       prerequisite; the pass itself is only built when the technique is actually selected.
     */

    constexpr ERenderTechniqueMask KnownTechniques = ERenderTechniqueMask::Raster | ERenderTechniqueMask::PathTracing;
    if ( ( InDesc.AllowedTechniques & ~KnownTechniques ) != ERenderTechniqueMask::None ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc,
                                "Allowed techniques contain a bit that is not a defined technique." );
    }
    const ERenderTechniqueMask Allowed = ResolveAllowedTechniques( InDesc.AllowedTechniques, InDesc.Technique );
    if ( Contains( Allowed, ERenderTechnique::PathTracing ) and not InDesc.PathTracingShaders.IsComplete() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc,
                                "Allowing the path tracing technique requires its compiled shader set (PathTracingShaders)." );
    }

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

    const RHI::FRHILimits &Limits = ( *Backend.Device )->GetLimits();
    MaxSampleCount                = Maths::Min( Limits.MaxColorSamples, Limits.MaxDepthSamples );
    AllowedTechniques             = Allowed;
    LUMEN_TRY( CheckSampleCount( InDesc.Settings ) );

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
    bHasCustomFeature  = InDesc.Feature.IsValid();
    PathTracingShaders = InDesc.PathTracingShaders;
    Assets.Reset( InDesc.ProxyCapacity, InDesc.AssetCapacity, Contains( Allowed, ERenderTechnique::PathTracing ) );
    {
        const HAL::TLockGuard<HAL::FPlatformMutex> LockGuard{ AssetMutex };
        AssetInbox.clear();
        AssetFailures.clear();
        AcceptedSettings = InDesc.Settings;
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
    Loop.Emplace( *Resources, Assets, *FeatureHost, InDesc.Feature, *SnapshotStream, *Device, RenderEnvironment,
                  PathTracingShaders, InDesc.Settings, Backend.VideoMemoryTotalBytes );

    /**
     * INFO: Start-time post features initialize before the render thread exists: nothing is in flight yet.
     */

    FRenderFrameStatus StartStatus{};
    for ( const FRenderPostFeature &PostFeature : InDesc.PostFeatures )
    {
        LUMEN_TRY( Loop->AddPostFeature( PostFeature, StartStatus ) );
    }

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

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererSession::RequestTechnique ( const ERenderTechnique InTechnique ) noexcept
{
    switch ( InTechnique )
    {
    case ERenderTechnique::Raster:
    case ERenderTechnique::PathTracing:
        break;
    default:
        return RendererFailure( ERendererError::InvalidDesc, "Requested technique is not a defined ERenderTechnique value." );
    }

    if ( not Executor.IsRunning() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::NotRunning, "Technique changes require a running renderer." );
    }
    if ( not Contains( AllowedTechniques, InTechnique ) ) [[unlikely]]
    {
        return RendererFailure( ERendererError::CapabilityUnsupported,
                                "Requested technique is not in the session's allowed set (FRendererDesc::AllowedTechniques)." );
    }
    if ( bHasCustomFeature ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidState,
                                "Technique changes are unavailable while a custom render feature replaces the default path." );
    }

    FAssetInboxItem Item;
    Item.Kind      = EAssetInboxKind::TechniqueChange;
    Item.Technique = InTechnique;
    return PublishAssetItem( std::move( Item ) );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererSession::RequestSettings ( const FRenderSettings &InSettings ) noexcept
{
    LUMEN_TRY( InSettings.Validate() );
    if ( not Executor.IsRunning() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::NotRunning, "Settings changes require a running renderer." );
    }
    LUMEN_TRY( CheckSampleCount( InSettings ) );

    FAssetInboxItem Item;
    Item.Kind     = EAssetInboxKind::SettingsChange;
    Item.Settings = InSettings;
    return PublishAssetItem( std::move( Item ) );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererSession::RequestAddPostFeature ( FRenderPostFeature InFeature ) noexcept
{
    if ( InFeature.Name.empty() or not InFeature.Feature.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "A post feature needs a non-empty name and a valid feature." );
    }
    if ( not Executor.IsRunning() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::NotRunning, "Post features require a running renderer." );
    }

    FAssetInboxItem Item;
    Item.Kind        = EAssetInboxKind::AddPostFeature;
    Item.PostFeature = std::move( InFeature );
    return PublishAssetItem( std::move( Item ) );
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererSession::RequestRemovePostFeature ( const FStringView InName ) noexcept
{
    if ( not Executor.IsRunning() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::NotRunning, "Post features require a running renderer." );
    }

    FAssetInboxItem Item;
    Item.Kind             = EAssetInboxKind::RemovePostFeature;
    Item.PostFeature.Name = FString( InName );
    return PublishAssetItem( std::move( Item ) );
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

    DrainAssetInbox( InOutStatus );
    if ( Loop )
    {
        InOutStatus.Technique = Loop->GetTechnique();
    }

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

Lumen::Bool Lumen::FRendererSession::HandleIdle ( FRenderFrameStatus &InOutStatus ) noexcept
{
    if ( not Loop )
    {
        return false;
    }
    if ( Loop->AwaitInFlightFrame( InOutStatus ) )
    {
        return true;
    }

    /**
     * INFO: An empty result here must not hide the failure the last command reported.
     */

    if ( TOptional<FRendererError> Error = Loop->TakeLastError() ) [[unlikely]]
    {
        Executor.SetLastError( std::move( Error ) );
    }

    /**
     * INFO: The frame that was asked for while the GPU was busy goes through the command path: assets created before it
     *       are uploaded first.
     */

    const TOptional<FRenderFrameRequest> Waiting = Loop->TakeWaitingFrame();
    if ( not Waiting )
    {
        return false;
    }
    HandleRenderCommand( FRenderCommand::MakeRender( *Waiting ), InOutStatus );
    return true;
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

Lumen::FRenderSettings Lumen::FRendererSession::GetSettings () noexcept
{
    const HAL::TLockGuard<HAL::FPlatformMutex> LockGuard{ AssetMutex };
    return AcceptedSettings;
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

    /**
     * INFO: Under the same lock as the item: the render thread cannot refuse settings before they are recorded here.
     */

    if ( AssetInbox[ItemIndex].Kind == EAssetInboxKind::SettingsChange )
    {
        AcceptedSettings = AssetInbox[ItemIndex].Settings;
    }
    return {};
}

/* */

void Lumen::FRendererSession::DrainAssetInbox ( FRenderFrameStatus &InOutStatus ) noexcept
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
        case EAssetInboxKind::TechniqueChange:
        {
            if ( not Loop ) [[unlikely]]
            {
                break;
            }
            const TExpected<void, FRendererError> Switched = Loop->SwitchTechnique( Item.Technique, InOutStatus );
            if ( not Switched ) [[unlikely]]
            {
                LUMEN_LOG_WARNING( LogRendererSession, "Technique switch to {} failed ({}): {}",
                                   Lumen::Meta::EnumName( Item.Technique ), Lumen::Meta::EnumName( Switched.Error().Code ),
                                   Switched.Error().Message );
                RecordFailure( FRenderAssetFailure{ .Kind    = ERenderAssetKind::Technique,
                                                    .Id      = static_cast<UInt64>( Item.Technique ),
                                                    .Message = std::move( Switched ).Error().Message } );
            }
            break;
        }
        case EAssetInboxKind::SettingsChange:
        {
            if ( not Loop ) [[unlikely]]
            {
                break;
            }
            const TExpected<void, FRendererError> Applied = Loop->ApplySettings( Item.Settings, InOutStatus );
            if ( not Applied ) [[unlikely]]
            {
                LUMEN_LOG_WARNING( LogRendererSession, "Settings change failed ({}): {}",
                                   Lumen::Meta::EnumName( Applied.Error().Code ), Applied.Error().Message );
                RestoreSettings( Item.Settings );
                RecordFailure( FRenderAssetFailure{
                    .Kind = ERenderAssetKind::Settings, .Id = 0ULL, .Message = std::move( Applied ).Error().Message } );
            }
            break;
        }
        case EAssetInboxKind::AddPostFeature:
        {
            if ( not Loop ) [[unlikely]]
            {
                break;
            }
            const FString Name                          = Item.PostFeature.Name;
            const TExpected<void, FRendererError> Added = Loop->AddPostFeature( std::move( Item.PostFeature ), InOutStatus );
            if ( not Added ) [[unlikely]]
            {
                LUMEN_LOG_WARNING( LogRendererSession, "Post feature '{}' was not added ({}): {}", Name,
                                   Lumen::Meta::EnumName( Added.Error().Code ), Added.Error().Message );
                RecordFailure( FRenderAssetFailure{ .Kind    = ERenderAssetKind::PostFeature,
                                                    .Id      = 0ULL,
                                                    .Message = Name + ": " + std::move( Added ).Error().Message } );
            }
            break;
        }
        case EAssetInboxKind::RemovePostFeature:
            if ( Loop )
            {
                Loop->RemovePostFeature( Item.PostFeature.Name, InOutStatus );
            }
            break;
        case EAssetInboxKind::TestSkyOverride:
            if ( Loop )
            {
                Loop->SetSkyOverrideForTest( Item.SkyOverride );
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

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRendererSession::CheckSampleCount ( const FRenderSettings &InSettings ) const noexcept
{
    /**
     * INFO: A session that never rasterizes has no use for the samples: any count stands there.
     */

    const FAntiAliasingSettings &AntiAliasing = InSettings.AntiAliasing;
    if ( Contains( AllowedTechniques, ERenderTechnique::Raster ) and AntiAliasing.Method == EAntiAliasingMethod::MSAA and
         AntiAliasing.Samples > MaxSampleCount ) [[unlikely]]
    {
        FString Message = "AntiAliasing.Samples is ";
        Message += ToString( static_cast<UInt64>( AntiAliasing.Samples ) );
        Message += ", but this GPU rasterizes at most ";
        Message += ToString( static_cast<UInt64>( MaxSampleCount ) );
        Message += " samples per pixel.";
        return RendererFailure( ERendererError::CapabilityUnsupported, std::move( Message ) );
    }
    return {};
}

/* */

void Lumen::FRendererSession::RestoreSettings ( const FRenderSettings &InRefused ) noexcept
{
    const HAL::TLockGuard<HAL::FPlatformMutex> LockGuard{ AssetMutex };
    if ( AcceptedSettings == InRefused )
    {
        AcceptedSettings = Loop->GetSettings();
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

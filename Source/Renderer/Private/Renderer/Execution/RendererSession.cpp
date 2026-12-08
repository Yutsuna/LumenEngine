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
     * INFO: Create frame resources, preferring an injected swapchain when available.
     */

    const TSharedPtr<RHI::IRHISwapchain> Swapchain = InjectedSwapchain.IsValid() ? InjectedSwapchain : Backend.Swapchain;
    LUMEN_EXPECT( FrameResources, CreateRenderFrameResources( *Device, InDesc, Extent, Swapchain ) );
    Resources.Emplace( std::move( FrameResources ) );

    /**
     * INFO: Reset asset storage, upload pending assets, and initialize the optional feature.
     */

    Assets.Reset( InDesc.ProxyCapacity, InDesc.AssetCapacity );
    LUMEN_TRY_EXPECT_ERROR( Assets.UploadPending( *Device, Resources->Channel.GetQueue() ) );
    Resources->Channel.SyncTimeline();

    if ( InDesc.Feature )
    {
        LUMEN_TRY_EXPECT_ERROR( InDesc.Feature->Initialize( *FeatureHost, InDesc.Extent ) );
    }
    Loop.Emplace( *Resources, Assets, *FeatureHost, InDesc.Feature, *SnapshotStream, *Device );

    /**
     * INFO: Start the executor with the configured command capacity and initial extent.
     */

    const TExpected<void, ERenderExecutorError> Started =
        Executor.Start( FRenderExecutorDesc{ .CommandCapacity = InDesc.CommandCapacity, .InitialExtent = InDesc.Extent }, *this );
    LUMEN_TRY_EXPECT_ERROR( Started );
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
    LUMEN_TRY_EXPECT_ERROR( Result );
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
    LUMEN_TRY_EXPECT_ERROR( Result );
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

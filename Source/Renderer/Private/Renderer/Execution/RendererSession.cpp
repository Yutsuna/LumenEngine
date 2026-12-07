/**
 * @file RendererSession.cpp
 * @brief Implements the renderer composition root and control plane.
 */

#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Types/RHICapabilities.hpp>

#include <Renderer/Execution/RendererSession.hpp>
#include <Rendering/RenderSnapshotStream.hpp>

#include <Templates/Unexpected.hpp>

/**
 * Private
 */

namespace
{

/** @brief Converts an executor failure into the facade's error set. */
[[nodiscard]] Lumen::ERendererError ToRendererError ( const Lumen::ERenderExecutorError InError ) noexcept
{
    switch ( InError )
    {
    case Lumen::ERenderExecutorError::QueueFull:
        return Lumen::ERendererError::QueueFull;
    case Lumen::ERenderExecutorError::NotRunning:
    case Lumen::ERenderExecutorError::AlreadyRunning:
        return Lumen::ERendererError::NotRunning;
    default:
        return Lumen::ERendererError::ExecutorFailed;
    }
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<void, Lumen::ERendererError> Lumen::FRendererSession::Start ( const FRendererDesc &InDesc ) noexcept
{
    if ( Executor.IsRunning() ) [[unlikely]]
    {
        return MakeUnexpected( ERendererError::AlreadyRunning );
    }

    /**
     * INFO: Validate all required inputs and capacities before selecting a backend.
     */

    if ( InDesc.SnapshotStream == nullptr or not InDesc.Extent.IsValid() or InDesc.CommandCapacity == 0ULL or
         InDesc.ProxyCapacity == 0ULL or InDesc.AssetCapacity == 0ULL ) [[unlikely]]
    {
        return MakeUnexpected( ERendererError::InvalidDesc );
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
        return MakeUnexpected( ERendererError::CapabilityUnsupported );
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

    if ( InDesc.Feature and not InDesc.Feature->Initialize( *FeatureHost, InDesc.Extent ).HasValue() ) [[unlikely]]
    {
        return MakeUnexpected( ERendererError::RHICreationFailed );
    }
    Loop.Emplace( *Resources, Assets, *FeatureHost, InDesc.Feature, *SnapshotStream, *Device );

    /**
     * INFO: Start the executor with the configured command capacity and initial extent.
     */

    const TExpected<void, ERenderExecutorError> Started =
        Executor.Start( FRenderExecutorDesc{ .CommandCapacity = InDesc.CommandCapacity, .InitialExtent = InDesc.Extent }, *this );
    if ( not Started ) [[unlikely]]
    {
        return MakeUnexpected( ToRendererError( Started.Error() ) );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::ERendererError> Lumen::FRendererSession::RequestRender ( const UInt64 InFrameIndex ) noexcept
{
    if ( not Executor.IsRunning() or SnapshotStream == nullptr ) [[unlikely]]
    {
        return MakeUnexpected( ERendererError::NotRunning );
    }

    const FRenderFrameRequest Request{
        .FrameIndex       = InFrameIndex,
        .SnapshotSequence = SnapshotStream->GetLastPublishedSequence(),
    };

    const TExpected<void, ERenderExecutorError> Result = Executor.Enqueue( FRenderCommand::MakeRender( Request ) );
    if ( not Result ) [[unlikely]]
    {
        return MakeUnexpected( ToRendererError( Result.Error() ) );
    }
    return {};
}

/* */

Lumen::TExpected<void, Lumen::ERendererError> Lumen::FRendererSession::RequestResize ( const FRenderExtent3D &InExtent ) noexcept
{
    if ( not InExtent.IsValid() ) [[unlikely]]
    {
        return MakeUnexpected( ERendererError::InvalidDesc );
    }
    if ( not Executor.IsRunning() ) [[unlikely]]
    {
        return MakeUnexpected( ERendererError::NotRunning );
    }

    const TExpected<void, ERenderExecutorError> Result = Executor.Enqueue( FRenderCommand::MakeResize( InExtent ) );
    if ( not Result ) [[unlikely]]
    {
        return MakeUnexpected( ToRendererError( Result.Error() ) );
    }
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
        Loop->Resize( InCommand.Extent, InOutStatus );
        break;
    case ERenderCommandType::Shutdown:
        Loop->Shutdown( InOutStatus );
        break;
    case ERenderCommandType::RecreateDevice:
        InOutStatus.Result = ERenderFrameResult::InvalidState;
        break;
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

Lumen::TExpected<void, Lumen::ERendererError>
Lumen::FRendererSession::RegisterGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept
{
    if ( Executor.IsRunning() ) [[unlikely]]
    {
        return MakeUnexpected( ERendererError::InvalidDesc );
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

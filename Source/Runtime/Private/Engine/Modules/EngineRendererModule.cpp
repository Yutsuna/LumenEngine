/**
 * @file EngineRendererModule.cpp
 * @brief Renderer session ownership and game-thread status/resize dispatch.
 */

#include <Engine/Modules/EngineRenderSessionState.hpp>
#include <Engine/Modules/EngineRendererModule.hpp>

#include <Renderer/Execution/Renderer.hpp>

#include <HAL/PlatformTime.hpp>
#include <Logging/Logger.hpp>
#include <Meta/Reflection.hpp>

/**
 * Private
 */

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogRuntimeRenderer, "RuntimeRenderer" );

} // namespace

/**
 * Public
 */

Lumen::Runtime::FEngineRendererModule::FEngineRendererModule ( FEngineBus &InBus, const FEngineConfig &InConfig ) noexcept
    : FEngineModule( InBus, "Renderer" ), Config( InConfig )
{
    /**
     * INFO: Seed the render extent from the configured window size.
     */

    Extent = MakeWindowExtent( Config.RenderingConfig.WindowWidth, Config.RenderingConfig.WindowHeight );
}

/* */

Lumen::Runtime::FEngineRendererModule::~FEngineRendererModule () noexcept
{
    OnStop();
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineRendererModule::OnStartImpl () noexcept
{
    /**
     * INFO: Advertise renderer status to the bus.
     */

    Advertise( Topics::Renderer::Status );

    /**
     * INFO: Respond to session open, geometry registration and resize requests.
     */

    Respond( Topics::Renderer::OpenSession, this, &FEngineRendererModule::OnOpenSession );
    Respond( Topics::Renderer::RegisterGeometry, this, &FEngineRendererModule::OnRegisterGeometry );
    Respond( Topics::Renderer::Resize, this, &FEngineRendererModule::OnRequestResize );

    /**
     * INFO: Track window state (optional: absent in headless runs) and dispatch per-frame work.
     */

    Subscribe( Topics::Window::State, this, &FEngineRendererModule::OnWindowState, EBusTopicNeed::Optional );
    Subscribe( Topics::Frame::PreRender, this, &FEngineRendererModule::OnTickPreRender );

    return {};
}

/* */

void Lumen::Runtime::FEngineRendererModule::OnStopImpl () noexcept
{
    /**
     * INFO: Close the active session, if any, so the renderer thread joins cleanly.
     */

    if ( ActiveSession.IsValid() )
    {
        CloseSession( *ActiveSession );
    }
}

/* */

void Lumen::Runtime::FEngineRendererModule::OnTickPreRender ( const FBusFrameTick &InTick ) noexcept
{
    static_cast<void>( InTick );

    /**
     * INFO: Skip dispatch when no session is open.
     */

    if ( not ActiveSession.IsValid() )
    {
        return;
    }
    if ( ActiveSession->IsCloseRequested() )
    {
        CloseSession( *ActiveSession );
        return;
    }

    Internal::FRenderSessionState &Session = *ActiveSession;

    /**
     * INFO: Flush a pending resize first, so the frame renders at the current extent.
     */

    if ( Session.PendingResize.HasValue() )
    {
        const FResizeResult Resized = FlushPendingResize( Session );
        if ( not Resized )
        {
            LUMEN_LOG_WARNING( LogRuntimeRenderer, "Resize request rejected ({}): {}",
                               Lumen::Meta::EnumName( Resized.Error().Code ), Resized.Error().Message );
        }
    }

    /**
     * INFO: Queue the latest frame, then publish any status change.
     */

    FlushPendingFrame( Session );
    PublishStatusIfChanged( Session );
}

/* */

void Lumen::Runtime::FEngineRendererModule::OnWindowState ( const FNativeWindowHandles &InHandles ) noexcept
{
    NativeWindow.Emplace( InHandles );

    /**
     * INFO: Ignore zero-sized extents (e.g. minimized window); the native window is never resized from here.
     */

    if ( InHandles.Width > 0U and InHandles.Height > 0U )
    {
        /**
         * INFO: Update the extent from the native window size; an unchanged extent (e.g. a
         *       WINDOWPOSCHANGED burst) forwards nothing to the session.
         */

        const FRenderExtent3D NewExtent = MakeWindowExtent( InHandles.Width, InHandles.Height );
        if ( NewExtent == Extent )
        {
            LUMEN_LOG_VERBOSE( LogRuntimeRenderer, "Window extent {}x{} unchanged; resize not forwarded.", NewExtent.Width,
                               NewExtent.Height );
        }
        else
        {
            Extent = NewExtent;

            /**
             * INFO: Forward the new extent to the active session, if any.
             */

            if ( ActiveSession.IsValid() )
            {
                const FResizeResult Resized = OnRequestResize( FBusRequestContext{}, Extent );
                if ( not Resized )
                {
                    LUMEN_LOG_WARNING( LogRuntimeRenderer, "Resize request rejected ({}): {}",
                                       Lumen::Meta::EnumName( Resized.Error().Code ), Resized.Error().Message );
                }
            }
        }
    }
}

/* */

Lumen::FOpenSessionResult Lumen::Runtime::FEngineRendererModule::OnOpenSession ( const FBusRequestContext &,
                                                                                 const FRenderSessionDesc &InDesc ) noexcept
{
    if ( ActiveSession.IsValid() and ActiveSession->IsCloseRequested() )
    {
        CloseSession( *ActiveSession );
    }

    /**
     * INFO: Only one render session may be open at a time.
     */

    if ( ActiveSession.IsValid() )
    {
        return RendererFailure( ERendererError::AlreadyRunning, "A render session is already open." );
    }

    /**
     * INFO: A valid world lease and extent are required to open a session.
     */

    if ( not InDesc.World.IsValid() or not Extent.IsValid() )
    {
        return RendererFailure( ERendererError::InvalidDesc, "Render session requires a valid world lease and extent." );
    }

    /**
     * INFO: Create the session state and take the world lease.
     */

    TSharedRef<Internal::FRenderSessionState> State = MakeShared<Internal::FRenderSessionState>();
    State->Owner                                    = this;
    State->World                                    = InDesc.World.GetLease();

    /**
     * INFO: Size readback only for headless rendering (no native window).
     */

    const Bool bReadback = InDesc.Readback == ERenderReadbackPolicy::WhenHeadless and not NativeWindow.HasValue();
    const FRendererDesc RendererDesc{
        .SnapshotStream  = &State->World->World.GetRenderSnapshotStream(),
        .Extent          = Extent,
        .NativeWindow    = NativeWindow,
        .Backend         = Config.RenderingConfig.Backend,
        .CommandCapacity = 8ULL,
        .Shaders         = InDesc.Shaders,
        .ProxyCapacity   = InDesc.ProxyCapacity,
        .AssetCapacity   = InDesc.AssetCapacity,
        .Readback =
            {
                .Capacity = bReadback ? static_cast<UInt64>( Extent.Width ) * static_cast<UInt64>( Extent.Height ) * 4ULL : 0ULL,
            },
        .Feature = InDesc.Feature,
    };

    /**
     * INFO: Register the geometry queued through RegisterGeometry; Start uploads it on the render
     *       thread before any feature initializes. Roll back the session state on failure.
     */

    for ( const FPendingGeometry &Geometry : PendingGeometries )
    {
        const FRenderGeometryAssetDesc GeometryDesc{
            .Id        = Geometry.Id,
            .Positions = { Geometry.Positions.data(), Geometry.Positions.size() },
            .Colors    = { Geometry.Colors.data(), Geometry.Colors.size() },
            .Indices   = { Geometry.Indices.data(), Geometry.Indices.size() },
        };
        const FRegisterGeometryResult Registered = State->Renderer.RegisterGeometry( GeometryDesc );
        if ( not Registered ) [[unlikely]]
        {
            /**
             * INFO: A geometry the renderer rejects would fail every later open too; drop the
             *       whole queue so corrected geometry can be re-registered. Start failures
             *       further below keep the queue for a retry.
             */

            PendingGeometries.clear();
            CloseSession( *State );
            return MakeUnexpected( Registered.Error() );
        }
    }

    /**
     * INFO: Start the renderer; roll back the session state on failure.
     */

    const TExpected<void, FRendererError> Started = State->Renderer.Start( RendererDesc );
    if ( not Started )
    {
        CloseSession( *State );
        return MakeUnexpected( Started.Error() );
    }

    /**
     * INFO: Mark the session active, drop the queued geometry (the renderer owns it now) and
     *       hand out its handle.
     */

    ActiveSession = State;
    PendingGeometries.clear();
    return FRenderSession( State );
}

/* */

Lumen::FRegisterGeometryResult
Lumen::Runtime::FEngineRendererModule::OnRegisterGeometry ( const FBusRequestContext &,
                                                            const FRenderGeometryAssetDesc &InDesc ) noexcept
{
    /**
     * INFO: Geometry uploads happen when a session starts, so registering while a session is
     *       active would never reach the device; reject it instead of pending it forever.
     *       Validity and capacity are enforced by the renderer at the next OpenSession, the
     *       first point where the session capacities are known.
     */

    if ( ActiveSession.IsValid() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidState, "Geometry must be registered before a render session is opened." );
    }

    /**
     * INFO: Copy the borrowed spans now: the caller owns the source data after this request returns.
     */

    FPendingGeometry Geometry;
    Geometry.Id = InDesc.Id;
    if ( not InDesc.Positions.empty() )
    {
        Geometry.Positions.assign( InDesc.Positions.begin(), InDesc.Positions.end() );
    }
    if ( not InDesc.Colors.empty() )
    {
        Geometry.Colors.assign( InDesc.Colors.begin(), InDesc.Colors.end() );
    }
    if ( not InDesc.Indices.empty() )
    {
        Geometry.Indices.assign( InDesc.Indices.begin(), InDesc.Indices.end() );
    }
    PendingGeometries.push_back( std::move( Geometry ) );
    return {};
}

/* */

Lumen::FResizeResult Lumen::Runtime::FEngineRendererModule::OnRequestResize ( const FBusRequestContext &,
                                                                              const FRenderExtent3D &InExtent ) noexcept
{
    /**
     * INFO: Reject invalid extents (e.g. a minimized, zero-sized window).
     */

    if ( not InExtent.IsValid() )
    {
        return RendererFailure( ERendererError::InvalidDesc, "Invalid render extent." );
    }

    /**
     * INFO: Always cache the extent, even without a session, for the next open.
     */

    Extent = InExtent;
    if ( ActiveSession.IsValid() )
    {
        /**
         * INFO: Stash the resize as pending and try to flush it immediately.
         */

        ActiveSession->PendingResize.Emplace( Extent );
        return FlushPendingResize( *ActiveSession );
    }
    return {};
}

/* */

Lumen::FResizeResult Lumen::Runtime::FEngineRendererModule::FlushPendingResize ( Internal::FRenderSessionState &InState ) noexcept
{
    /**
     * INFO: Forward the pending resize to the renderer.
     */

    const FResizeResult Result = InState.Renderer.RequestResize( *InState.PendingResize );

    /**
     * INFO: Keep the resize pending on QueueFull (retry next tick); drop it otherwise.
     */

    if ( Result or Result.Error().Code != ERendererError::QueueFull )
    {
        InState.PendingResize.Reset();
    }
    return Result;
}

/* */

void Lumen::Runtime::FEngineRendererModule::FlushPendingFrame /**<NOLINT(readability-convert-member-functions-to-static) */
    ( Internal::FRenderSessionState &InState ) const noexcept
{
    /**
     * INFO: Request frame 0 first, then only frames completed since the last request.
     */

    const UInt64 LastCompletedFrame = InState.World->LastCompletedFrame.load( std::memory_order_relaxed );
    if ( not InState.LastRequestedFrame.HasValue() )
    {
        InState.PendingFrame.Emplace( 0ULL );
    }
    else if ( LastCompletedFrame > *InState.LastRequestedFrame )
    {
        InState.PendingFrame.Emplace( LastCompletedFrame );
    }

    if ( not InState.PendingFrame.HasValue() )
    {
        return;
    }

    /**
     * INFO: Queue the pending frame; keep it for retry only on QueueFull.
     */

    const TExpected<void, FRendererError> Queued = InState.Renderer.RequestRender( *InState.PendingFrame );
    if ( Queued )
    {
        InState.LastRequestedFrame.Emplace( *InState.PendingFrame );
        InState.PendingFrame.Reset();
    }
    else
    {
        LUMEN_LOG_WARNING( LogRuntimeRenderer, "Render request rejected ({}): {}", Lumen::Meta::EnumName( Queued.Error().Code ),
                           Queued.Error().Message );
        if ( Queued.Error().Code != ERendererError::QueueFull )
        {
            InState.PendingFrame.Reset();
        }
    }
}

/* */

void Lumen::Runtime::FEngineRendererModule::PublishStatusIfChanged ( Internal::FRenderSessionState &InState ) noexcept
{
    /**
     * INFO: Swap status buffers so GetStatus reads the render thread's latest snapshot.
     */

    const FRenderFrameStatus Previous = InState.Renderer.GetStatus();
    InState.Renderer.SwapStatusBuffers();
    const FRenderFrameStatus &Current = InState.Renderer.GetStatus();

    /**
     * INFO: Publish only on change, to avoid redundant bus traffic.
     */

    if ( Current != Previous )
    {
        Publish( Topics::Renderer::Status, Current );
    }

    /**
     * INFO: Log each distinct frame failure once; reset the guard on recovery.
     */

    const Bool bFrameFailed =
        Current.Result == ERenderFrameResult::DeviceLost or Current.Result == ERenderFrameResult::DeviceClosed or
        Current.Result == ERenderFrameResult::RHIError or Current.Result == ERenderFrameResult::GraphError or
        Current.Result == ERenderFrameResult::CapacityExceeded or Current.Result == ERenderFrameResult::SwapchainOutOfDate or
        Current.Result == ERenderFrameResult::InvalidState;

    if ( not bFrameFailed )
    {
        InState.LastLoggedFrameError.Reset();
        return;
    }
    const TOptional<FRendererError> &Error = InState.Renderer.GetLastError();
    if ( not Error or ( InState.LastLoggedFrameError and *InState.LastLoggedFrameError == *Error ) )
    {
        return;
    }

    /**
     * INFO: Device/RHI failures log as errors; other frame failures as warnings.
     */

    if ( Current.Result == ERenderFrameResult::DeviceLost or Current.Result == ERenderFrameResult::DeviceClosed or
         Current.Result == ERenderFrameResult::RHIError )
    {
        LUMEN_LOG_ERROR( LogRuntimeRenderer, "Render frame failed ({}): {}", Lumen::Meta::EnumName( Error->Code ),
                         Error->Message );
    }
    else
    {
        LUMEN_LOG_WARNING( LogRuntimeRenderer, "Render frame failed ({}): {}", Lumen::Meta::EnumName( Error->Code ),
                           Error->Message );
    }
    InState.LastLoggedFrameError.Emplace( *Error );
}

/* */

void Lumen::Runtime::FEngineRendererModule::CloseSession ( Internal::FRenderSessionState &InState ) noexcept
{
    /**
     * INFO: Only the owning module may close this session.
     */

    if ( InState.Owner != this )
    {
        return;
    }
    InState.RequestClose();

    /**
     * INFO: Stop the renderer and join its thread before releasing the world lease.
     */

    const Float64 StartedSeconds = HAL::FPlatformTime::Seconds();
    InState.Renderer.RequestStop();
    InState.Renderer.Join();
    const Float64 JoinSeconds = HAL::FPlatformTime::Seconds() - StartedSeconds;

    /**
     * INFO: Warn when the join exceeds the shutdown budget.
     */

    if ( JoinSeconds > JoinWarningSeconds )
    {
        LUMEN_LOG_WARNING( LogRuntimeRenderer, "Renderer shutdown join took {:.3f} ms.", JoinSeconds * 1000.0 );
    }

    /**
     * INFO: Release the world lease and clear the active session, if still current.
     */

    InState.World.Reset();
    InState.Owner = nullptr;
    if ( ActiveSession.Get() == &InState )
    {
        ActiveSession.Reset();
    }
}

/**
 * @file EngineRendererModule.cpp
 * @brief Renderer session ownership and game-thread status/resize dispatch.
 */

#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineRenderSessionState.hpp>

#include <Renderer/Execution/Renderer.hpp>

#include <HAL/PlatformTime.hpp>
#include <Logging/Logger.hpp>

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
    Extent = {
        .Width  = Config.RenderingConfig.WindowWidth,
        .Height = Config.RenderingConfig.WindowHeight,
        .Depth  = 1U,
    };
}

/* */

Lumen::Runtime::FEngineRendererModule::~FEngineRendererModule () noexcept
{
    OnStop();
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineRendererModule::OnStart () noexcept
{
    Advertise( Topics::Renderer::Status );

    Respond( Topics::Renderer::OpenSession, this, &FEngineRendererModule::OnOpenSession );
    Respond( Topics::Renderer::Resize, this, &FEngineRendererModule::OnRequestResize );

    Subscribe<&FEngineRendererModule::OnWindowState>( Topics::Window::State, this, EBusTopicNeed::Optional );
    Subscribe<&FEngineRendererModule::OnTickPreRender>( Topics::Frame::PreRender, this );

    return {};
}

/* */

void Lumen::Runtime::FEngineRendererModule::OnStop () noexcept
{
    if ( ActiveSession.IsValid() )
    {
        CloseSession( *ActiveSession );
    }
    FEngineModule::OnStop();
}

/* */

void Lumen::Runtime::FEngineRendererModule::OnTickPreRender ( const FBusFrameTick &InTick ) noexcept
{
    static_cast<void>( InTick );
    if ( not ActiveSession.IsValid() )
    {
        return;
    }
    Internal::FRenderSessionState &Session = *ActiveSession;

    if ( Session.PendingResize.HasValue() )
    {

        /**
         * INFO: Resize the renderer to the pending extent.
         */

        const TExpected<void, ERendererError> Resized = Session.Renderer.RequestResize( *Session.PendingResize );
        if ( Resized or Resized.Error() != ERendererError::QueueFull )
        {
            Session.PendingResize.Reset();
        }
    }

    if ( not Session.bHasRequestedFrame )
    {
        Session.PendingFrame.Emplace( 0ULL );
    }

    else if ( Session.World->LastCompletedFrame > Session.LastRequestedFrame )
    {
        Session.PendingFrame.Emplace( Session.World->LastCompletedFrame );
    }

    if ( Session.PendingFrame.HasValue() )
    {

        /**
         * INFO: Queue the pending frame for rendering.
         */

        const TExpected<void, ERendererError> Queued = Session.Renderer.RequestRender( *Session.PendingFrame );
        if ( Queued )
        {
            Session.LastRequestedFrame = *Session.PendingFrame;
            Session.bHasRequestedFrame = true;
            Session.PendingFrame.Reset();
        }

        else if ( Queued.Error() != ERendererError::QueueFull )
        {
            LUMEN_LOG_WARNING( LogRuntimeRenderer, "Render request rejected with error {}.",
                               static_cast<UInt32>( Queued.Error() ) );
            Session.PendingFrame.Reset();
        }
    }

    /**
     * INFO: Swap the status buffers and publish the updated status if it has changed.
     */

    const FRenderFrameStatus Previous = Session.Renderer.GetStatus();
    Session.Renderer.SwapStatusBuffers();
    const FRenderFrameStatus &Current = Session.Renderer.GetStatus();

    if ( Current != Previous )
    {
        Publish( Topics::Renderer::Status, Current );
    }
}

/* */

void Lumen::Runtime::FEngineRendererModule::OnWindowState ( const FNativeWindowHandles &InHandles ) noexcept
{
    NativeWindow.Emplace( InHandles );

    if ( InHandles.Width > 0U and InHandles.Height > 0U )
    {
        Extent = {
            .Width  = InHandles.Width,
            .Height = InHandles.Height,
            .Depth  = 1U,
        };

        if ( ActiveSession.IsValid() )
        {

            /**
             * INFO: Resize the renderer to the new window extent.
             */

            const TExpected<void, ERendererError> Resized = OnRequestResize( Extent );
            if ( not Resized and Resized.Error() != ERendererError::QueueFull )
            {
                LUMEN_LOG_WARNING( LogRuntimeRenderer, "Resize request rejected with error {}.",
                                   static_cast<UInt32>( Resized.Error() ) );
            }
        }
    }
}

/* */

Lumen::FOpenSessionResult Lumen::Runtime::FEngineRendererModule::OnOpenSession ( const FRenderSessionDesc &InDesc ) noexcept
{
    if ( ActiveSession.IsValid() )
    {
        return MakeUnexpected( ERendererError::AlreadyRunning );
    }

    if ( InDesc.World == nullptr or not InDesc.World->IsValid() or not Extent.IsValid() )
    {
        return MakeUnexpected( ERendererError::InvalidDesc );
    }

    TSharedRef<Internal::FRenderSessionState> State = MakeShared<Internal::FRenderSessionState>();
    State->Owner                                    = this;
    State->World                                    = InDesc.World->GetLease();

    const Bool bReadback = InDesc.Readback == ERenderReadbackPolicy::WhenHeadless and not NativeWindow.HasValue();
    const FRendererDesc RendererDesc{
        .SnapshotStream  = &State->World->World.GetRenderSnapshotStream(),
        .Extent          = Extent,
        .NativeWindow    = NativeWindow,
        .Backend         = Config.RenderingConfig.Backend,
        .CommandCapacity = 8ULL,
        .Shaders         = {},
        .ProxyCapacity   = 1ULL,
        .AssetCapacity   = 1ULL,
        .Readback =
            {
                .Capacity = bReadback ? static_cast<UInt64>( Extent.Width ) * static_cast<UInt64>( Extent.Height ) * 4ULL : 0ULL,
            },
        .Feature = InDesc.Feature,
    };
    const TExpected<void, ERendererError> Started = State->Renderer.Start( RendererDesc );
    if ( not Started )
    {
        State->Renderer.RequestShutdown();
        State->Renderer.Join();
        State->World.Reset();
        State->Owner = nullptr;
        return MakeUnexpected( Started.Error() );
    }

    ActiveSession = State;
    return FRenderSession( State );
}

/* */

Lumen::FResizeResult Lumen::Runtime::FEngineRendererModule::OnRequestResize ( const FRenderExtent3D &InExtent ) noexcept
{
    if ( not InExtent.IsValid() )
    {
        return MakeUnexpected( ERendererError::InvalidDesc );
    }
    Extent = InExtent;
    if ( ActiveSession.IsValid() )
    {
        ActiveSession->PendingResize.Emplace( Extent );
        const TExpected<void, ERendererError> Result = ActiveSession->Renderer.RequestResize( Extent );
        if ( Result )
        {
            ActiveSession->PendingResize.Reset();
        }
        return Result;
    }
    return {};
}

/* */

void Lumen::Runtime::FEngineRendererModule::CloseSession ( Internal::FRenderSessionState &InState ) noexcept
{
    if ( InState.Owner != this )
    {
        return;
    }
    const Float64 StartedSeconds = HAL::FPlatformTime::Seconds();
    InState.Renderer.RequestShutdown();
    InState.Renderer.Join();
    const Float64 JoinSeconds = HAL::FPlatformTime::Seconds() - StartedSeconds;
    if ( JoinSeconds > JoinWarningSeconds )
    {
        LUMEN_LOG_WARNING( LogRuntimeRenderer, "Renderer shutdown join took {:.3f} ms.", JoinSeconds * 1000.0 );
    }
    InState.World.Reset();
    InState.Owner = nullptr;
    if ( ActiveSession.Get() == &InState )
    {
        ActiveSession.Reset();
    }
}

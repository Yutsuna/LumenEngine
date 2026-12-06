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

[[nodiscard]] Lumen::FRenderExtent3D MakeExtent ( const Lumen::UInt32 InWidth, const Lumen::UInt32 InHeight ) noexcept
{
    return {
        .Width  = InWidth,
        .Height = InHeight,
        .Depth  = 1U,
    };
}

} // namespace

/**
 * Public
 */

Lumen::Runtime::FEngineRendererModule::FEngineRendererModule ( FEngineBus &InBus, const FEngineConfig &InConfig ) noexcept
    : FEngineModule( InBus, "Renderer" ), Config( InConfig )
{
    Extent = MakeExtent( Config.RenderingConfig.WindowWidth, Config.RenderingConfig.WindowHeight );
}

/* */

Lumen::Runtime::FEngineRendererModule::~FEngineRendererModule () noexcept
{
    OnStop();
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineRendererModule::OnStartImpl () noexcept
{
    Advertise( Topics::Renderer::Status );

    Respond( Topics::Renderer::OpenSession, this, &FEngineRendererModule::OnOpenSession );
    Respond( Topics::Renderer::Resize, this, &FEngineRendererModule::OnRequestResize );

    Subscribe<&FEngineRendererModule::OnWindowState>( Topics::Window::State, this, EBusTopicNeed::Optional );
    Subscribe<&FEngineRendererModule::OnTickPreRender>( Topics::Frame::PreRender, this );

    return {};
}

/* */

void Lumen::Runtime::FEngineRendererModule::OnStopImpl () noexcept
{
    if ( ActiveSession.IsValid() )
    {
        CloseSession( *ActiveSession );
    }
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
        const FResizeResult Resized = FlushPendingResize( Session );
        if ( not Resized and Resized.Error() != ERendererError::QueueFull )
        {
            LUMEN_LOG_WARNING( LogRuntimeRenderer, "Resize request rejected with error {}.",
                               static_cast<UInt32>( Resized.Error() ) );
        }
    }

    FlushPendingFrame( Session );
    PublishStatusIfChanged( Session );
}

/* */

void Lumen::Runtime::FEngineRendererModule::OnWindowState ( const FNativeWindowHandles &InHandles ) noexcept
{
    NativeWindow.Emplace( InHandles );

    if ( InHandles.Width > 0U and InHandles.Height > 0U )
    {
        Extent = MakeExtent( InHandles.Width, InHandles.Height );

        if ( ActiveSession.IsValid() )
        {
            const FResizeResult Resized = OnRequestResize( Extent );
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
        CloseSession( *State );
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
        return FlushPendingResize( *ActiveSession );
    }
    return {};
}

/* */

Lumen::FResizeResult Lumen::Runtime::FEngineRendererModule::FlushPendingResize ( Internal::FRenderSessionState &InState ) noexcept
{
    const FResizeResult Result = InState.Renderer.RequestResize( *InState.PendingResize );
    if ( Result or Result.Error() != ERendererError::QueueFull )
    {
        InState.PendingResize.Reset();
    }
    return Result;
}

/* */

void Lumen::Runtime::FEngineRendererModule::FlushPendingFrame ( Internal::FRenderSessionState &InState ) noexcept
{
    if ( not InState.LastRequestedFrame.HasValue() )
    {
        InState.PendingFrame.Emplace( 0ULL );
    }
    else if ( InState.World->LastCompletedFrame > *InState.LastRequestedFrame )
    {
        InState.PendingFrame.Emplace( InState.World->LastCompletedFrame );
    }

    if ( not InState.PendingFrame.HasValue() )
    {
        return;
    }

    /**
     * INFO: Queue the pending frame for rendering.
     */

    const TExpected<void, ERendererError> Queued = InState.Renderer.RequestRender( *InState.PendingFrame );
    if ( Queued )
    {
        InState.LastRequestedFrame.Emplace( *InState.PendingFrame );
        InState.PendingFrame.Reset();
    }
    else if ( Queued.Error() != ERendererError::QueueFull )
    {
        LUMEN_LOG_WARNING( LogRuntimeRenderer, "Render request rejected with error {}.",
                           static_cast<UInt32>( Queued.Error() ) );
        InState.PendingFrame.Reset();
    }
}

/* */

void Lumen::Runtime::FEngineRendererModule::PublishStatusIfChanged ( Internal::FRenderSessionState &InState ) noexcept
{
    /**
     * INFO: Swap the status buffers and publish the updated status if it has changed.
     */

    const FRenderFrameStatus Previous = InState.Renderer.GetStatus();
    InState.Renderer.SwapStatusBuffers();
    const FRenderFrameStatus &Current = InState.Renderer.GetStatus();

    if ( Current != Previous )
    {
        Publish( Topics::Renderer::Status, Current );
    }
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

/**
 * @file LaunchRendererModule.cpp
 * @brief Renderer session ownership and game-thread status/resize dispatch.
 */

#include "Meta/Reflection.hpp"
#include <Engine/Modules/LaunchRendererModule.hpp>

#include <Engine/Modules/LaunchWorldLease.hpp>
#include <Execution/Renderer.hpp>
#include <Generic/GenericNativeWindowHandles.hpp>
#include <HAL/PlatformTime.hpp>
#include <Logging/Logger.hpp>

#include <utility>

struct Lumen::Launch::Internal::FRenderSessionState
{
    FLaunchRendererModule *Owner   = nullptr;
    TUniquePtr<FRenderer> Renderer = MakeUnique<FRenderer>();
    TSharedPtr<FWorldLease> World;
    Maths::FVec2i AppliedExtent;
    TOptional<UInt64> PendingFrame;
    TOptional<FRenderExtent3D> PendingResize;
    UInt64 LastRequestedFrame = 0ULL;
    Bool bHasRequestedFrame   = false;
};

/**
 * Private
 */

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogLaunchRenderer, "LaunchRenderer" );

Lumen::TOptional<Lumen::FRenderSurfaceDesc> ToRenderSurface ( const Lumen::FNativeWindowHandles &InHandles ) noexcept
{
    const Lumen::FStringView Source = Lumen::Meta::EnumName( InHandles.WindowSystem );
    if ( Source.empty() or InHandles.NativeWindow == 0U )
    {
        return {};
    }
    Lumen::FRenderSurfaceDesc Desc;
    Desc.Source                 = Lumen::FString( Source );
    Desc.NativeWindow           = InHandles.NativeWindow;
    Desc.NativeDisplay          = InHandles.NativeDisplay;
    Desc.NativeWindowAttachment = InHandles.NativeWindowAttachment;
    Desc.bRequiresDisplay       = InHandles.NativeDisplay != 0U;
    Desc.bPresent               = true;
    Desc.InitialExtent          = { .Width = InHandles.Width, .Height = InHandles.Height, .Depth = 1U };
    return Lumen::TOptional<Lumen::FRenderSurfaceDesc>( Desc );
}

} // namespace

/**
 * Public
 */

LUMEN_REGISTER_MODULE( Lumen::Launch::FLaunchRendererModule )

Lumen::Launch::FRenderSession::FRenderSession ( TSharedPtr<Internal::FRenderSessionState> InState ) noexcept
    : State( std::move( InState ) )
{
    /* */
}

Lumen::Launch::FRenderSession::FRenderSession ( FRenderSession &&InOther ) noexcept : State( std::move( InOther.State ) )
{
    /* */
}

Lumen::Launch::FRenderSession &Lumen::Launch::FRenderSession::operator=( FRenderSession &&InOther ) noexcept
{
    if ( this != &InOther )
    {
        Reset();
        State = std::move( InOther.State );
    }
    return *this;
}

Lumen::Launch::FRenderSession::~FRenderSession () noexcept
{
    Reset();
}

void Lumen::Launch::FRenderSession::Reset () noexcept
{
    if ( State.IsValid() and State->Owner != nullptr )
    {
        State->Owner->CloseSession( *State );
    }
    State.Reset();
}

Lumen::Bool Lumen::Launch::FRenderSession::IsActive () const noexcept
{
    return State.IsValid() and State->Renderer.IsValid() and State->Renderer->IsRunning();
}

Lumen::Launch::TLaunchResult<void> Lumen::Launch::FLaunchRendererModule::Initialize () noexcept
{
    Surface.Source        = "Headless";
    Surface.bPresent      = false;
    Surface.InitialExtent = { .Width = 1280U, .Height = 720U, .Depth = 1U };

    const auto Requested = GetCommandLine().GetValue( "renderer" );
    if ( Requested )
    {
        Backend = FString( *Requested );
    }
    return {};
}

Lumen::Launch::FLaunchRendererModule::~FLaunchRendererModule () noexcept
{
    WindowResizeSubscription.Reset();
    if ( ActiveSession.IsValid() )
    {
        CloseSession( *ActiveSession );
    }
}

void Lumen::Launch::FLaunchRendererModule::OnBound ( IWindowService &InWindow ) noexcept
{
    const auto Handles = InWindow.GetNativeHandles();
    if ( Handles )
    {
        const auto Converted = ToRenderSurface( *Handles );
        if ( Converted )
        {
            Surface = *Converted;
        }
    }

    const Maths::FVec2i Size = InWindow.GetExtent();
    if ( Size.X > 0 and Size.Y > 0 )
    {
        Surface.InitialExtent = { .Width = static_cast<UInt32>( Size.X ), .Height = static_cast<UInt32>( Size.Y ), .Depth = 1U };
    }
    WindowResizeSubscription = InWindow.OnResized().Subscribe<&FLaunchRendererModule::OnWindowResized>( this );
}

void Lumen::Launch::FLaunchRendererModule::OnUnbound ( IWindowService & ) noexcept
{
    WindowResizeSubscription.Reset();
    if ( ActiveSession.IsValid() )
    {
        CloseSession( *ActiveSession );
    }
    Surface = FRenderSurfaceDesc{
        .Source = "Headless", .bPresent = false, .InitialExtent = { .Width = 1280U, .Height = 720U, .Depth = 1U } };
}

void Lumen::Launch::FLaunchRendererModule::OnWindowResized ( const Maths::FVec2i InExtent ) noexcept
{
    const auto Result = RequestResize( InExtent );
    if ( not Result and Result.Error() != ERendererError::QueueFull )
    {
        LUMEN_LOG_WARNING( LogLaunchRenderer, "Resize request rejected with error {}.", static_cast<UInt32>( Result.Error() ) );
    }
}

Lumen::TExpected<Lumen::Launch::FRenderSession, Lumen::ERendererError>
Lumen::Launch::FLaunchRendererModule::OpenSession ( const FRenderSessionDesc &InDesc ) noexcept
{
    if ( ActiveSession.IsValid() )
    {
        return MakeUnexpected( ERendererError::AlreadyRunning );
    }
    if ( InDesc.World == nullptr or not InDesc.World->IsValid() )
    {
        return MakeUnexpected( ERendererError::InvalidDesc );
    }

    const Maths::FVec2i Size = GetExtent();
    if ( Size.X <= 0 or Size.Y <= 0 )
    {
        return MakeUnexpected( ERendererError::InvalidDesc );
    }
    const FRenderExtent3D Extent{ .Width = static_cast<UInt32>( Size.X ), .Height = static_cast<UInt32>( Size.Y ), .Depth = 1U };
    Surface.InitialExtent = Extent;

    TSharedRef<Internal::FRenderSessionState> State = MakeShared<Internal::FRenderSessionState>();
    State->Owner                                    = this;
    State->World                                    = InDesc.World->GetLease();
    State->AppliedExtent                            = Size;

    const Bool bReadback = InDesc.Readback == ERenderReadbackPolicy::WhenHeadless and not Surface.bPresent;
    const FRendererDesc RendererDesc{
        .SnapshotStream  = &State->World->World->GetRenderSnapshotStream(),
        .Extent          = Extent,
        .Surface         = Surface,
        .Backend         = Backend,
        .CommandCapacity = 8ULL,
        .Shaders         = {},
        .ProxyCapacity   = 1ULL,
        .AssetCapacity   = 1ULL,
        .Readback        = { .Capacity = bReadback ? static_cast<UInt64>( Extent.Width ) * Extent.Height * 4ULL : 0ULL },
        .Feature         = InDesc.Feature,
    };
    const auto Started = State->Renderer->Start( RendererDesc );
    if ( not Started )
    {
        State->Renderer->RequestShutdown();
        State->Renderer->Join();
        State->Renderer.Reset();
        State->World.Reset();
        State->Owner = nullptr;
        return MakeUnexpected( Started.Error() );
    }

    ActiveSession = State;
    return FRenderSession( State );
}

void Lumen::Launch::FLaunchRendererModule::CloseSession ( Internal::FRenderSessionState &InState ) noexcept
{
    if ( InState.Owner != this )
    {
        return;
    }

    if ( InState.Renderer.IsValid() )
    {
        const Float64 StartedSeconds = HAL::FPlatformTime::Seconds();
        InState.Renderer->RequestShutdown();
        InState.Renderer->Join();
        const Float64 JoinSeconds = HAL::FPlatformTime::Seconds() - StartedSeconds;
        if ( JoinSeconds > JoinWarningSeconds )
        {
            LUMEN_LOG_WARNING( LogLaunchRenderer, "Renderer shutdown join took {:.3f} ms.", JoinSeconds * 1000.0 );
        }
        InState.Renderer.Reset();
    }
    InState.World.Reset();
    InState.Owner = nullptr;
    if ( ActiveSession.Get() == &InState )
    {
        ActiveSession.Reset();
    }
}

Lumen::Maths::FVec2i Lumen::Launch::FLaunchRendererModule::GetExtent () const noexcept
{
    if ( ActiveSession.IsValid() )
    {
        return ActiveSession->AppliedExtent;
    }
    return { static_cast<Int32>( Surface.InitialExtent.Width ), static_cast<Int32>( Surface.InitialExtent.Height ) };
}

Lumen::FStringView Lumen::Launch::FLaunchRendererModule::GetDeviceDescription () const noexcept
{
    if ( ActiveSession.IsValid() and not ActiveSession->Renderer->GetDeviceName().empty() )
    {
        return ActiveSession->Renderer->GetDeviceName();
    }
    return Surface.Source;
}

Lumen::TExpected<void, Lumen::ERendererError>
Lumen::Launch::FLaunchRendererModule::RequestResize ( const Maths::FVec2i InExtent ) noexcept
{
    if ( InExtent.X <= 0 or InExtent.Y <= 0 )
    {
        return MakeUnexpected( ERendererError::InvalidDesc );
    }

    const FRenderExtent3D Extent{
        .Width = static_cast<UInt32>( InExtent.X ), .Height = static_cast<UInt32>( InExtent.Y ), .Depth = 1U };
    if ( not ActiveSession.IsValid() )
    {
        Surface.InitialExtent = Extent;
        return {};
    }

    ActiveSession->PendingResize.Emplace( Extent );
    const auto Result = ActiveSession->Renderer->RequestResize( Extent );
    if ( Result )
    {
        ActiveSession->PendingResize.Reset();
    }
    return Result;
}

Lumen::Launch::IRenderService::FStatusEvent &Lumen::Launch::FLaunchRendererModule::OnStatus () noexcept
{
    return StatusEvents;
}

Lumen::Launch::IRenderService::FResizeEvent &Lumen::Launch::FLaunchRendererModule::OnResized () noexcept
{
    return ResizeEvents;
}

void Lumen::Launch::FLaunchRendererModule::Tick ( const Float64 LUMEN_UNUSED InDeltaSeconds,
                                                  const Float64 LUMEN_UNUSED InAlpha ) noexcept
{
    if ( not ActiveSession.IsValid() )
    {
        return;
    }

    Internal::FRenderSessionState &Session = *ActiveSession;

    if ( Session.PendingResize )
    {
        const auto Resized = Session.Renderer->RequestResize( *Session.PendingResize );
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
    if ( Session.PendingFrame and Session.World->LastCompletedFrame > *Session.PendingFrame )
    {
        Session.PendingFrame.Emplace( Session.World->LastCompletedFrame );
    }

    if ( Session.PendingFrame )
    {

        const auto Queued = Session.Renderer->RequestRender( *Session.PendingFrame );
        if ( Queued )
        {
            Session.LastRequestedFrame = *Session.PendingFrame;
            Session.bHasRequestedFrame = true;
            Session.PendingFrame.Reset();
        }
        else if ( Queued.Error() != ERendererError::QueueFull )
        {
            LUMEN_LOG_WARNING( LogLaunchRenderer, "Render request rejected with error {}.",
                               static_cast<UInt32>( Queued.Error() ) );
        }
    }

    const FRenderFrameStatus Previous = Session.Renderer->GetStatus();
    Session.Renderer->SwapStatusBuffers();
    const FRenderFrameStatus &Current = Session.Renderer->GetStatus();

    if ( Current != Previous )
    {
        StatusEvents.Broadcast( Current );
    }

    const Maths::FVec2i CurrentExtent{ static_cast<Int32>( Current.Extent.Width ), static_cast<Int32>( Current.Extent.Height ) };
    if ( CurrentExtent != Session.AppliedExtent )
    {
        Session.AppliedExtent = CurrentExtent;
        ResizeEvents.Broadcast( CurrentExtent );
    }
}

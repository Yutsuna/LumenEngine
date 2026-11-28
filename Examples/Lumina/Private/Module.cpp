/**
 * @file Module.cpp
 * @brief Lumina service composition and input-to-orbit adaptation.
 */

#include <Module.hpp>

#include <LogLumina.hpp>
#include <PathTracerExtension.hpp>

#include <Maths/Macros.hpp>

#include <charconv>
#include <utility>

namespace
{
Lumen::TUnexpected<Lumen::Launch::FLaunchError> LuminaFailure ( const Lumen::FStringView InMessage ) noexcept
{
    return Lumen::Launch::LaunchFailure( Lumen::Launch::ELaunchStage::Init, Lumen::Launch::ELaunchErrorCode::ModuleCreationFailed,
                                         InMessage );
}

void LogIngressResult ( const Lumen::TExpected<void, Lumen::EWorldIngressError> &InResult ) noexcept
{
    if ( not InResult )
    {
        LUMEN_LOG_WARNING( Lumen::LogLumina, "Camera input was rejected: journal error {}.",
                           static_cast<Lumen::UInt32>( InResult.Error() ) );
    }
}
} // namespace

LUMEN_REGISTER_MODULE( Lumen::FLuminaModule )
const Lumen::FLogCategory Lumen::LogLumina{ "Lumina" };

Lumen::Launch::TLaunchResult<void> Lumen::FLuminaModule::Initialize () noexcept
{
    auto CreatedWorld = Deps.Worlds->CreateWorld( FWorldDesc{
        .WorkerCount             = 1U,
        .MaxFixedStepsPerTick    = 8U,
        .MaxActors               = 1ULL,
        .DeferredCommandCapacity = 16ULL,
        .ActorOutboxCapacity     = 4ULL,
        .EmissionCapacity        = 16ULL,
        .FixedDeltaTime          = GetConfig().FixedStep,
        .RenderCapacities        = { .TransformCapacity = 1ULL, .CameraCapacity = 1ULL },
    } );
    if ( not CreatedWorld )
    {
        return MakeUnexpected( std::move( CreatedWorld ).Error() );
    }
    World = std::move( *CreatedWorld );

    const Maths::FVec2i InitialSize = Deps.Renderer->GetExtent();
    if ( InitialSize.X <= 0 or InitialSize.Y <= 0 )
    {
        return LuminaFailure( "Lumina received an invalid renderer extent" );
    }
    const Float32 InitialAspect  = static_cast<Float32>( InitialSize.X ) / static_cast<Float32>( InitialSize.Y );
    const auto CameraInitialized = Orbit.Initialize( *World.Get(), *World.GetJournal(), InitialAspect );
    if ( not CameraInitialized )
    {
        return LuminaFailure( "Lumina could not initialize its orbital camera" );
    }

    auto OpenedSession = Deps.Renderer->OpenSession( Launch::FRenderSessionDesc{
        .World    = &World,
        .Feature  = MakeShared<FLuminaPathTracerExtension>(),
        .Readback = Launch::ERenderReadbackPolicy::WhenHeadless,
    } );
    if ( not OpenedSession )
    {
        LUMEN_LOG_ERROR( LogLumina, "Lumina renderer failed to start with error {}.",
                         static_cast<UInt32>( OpenedSession.Error() ) );
        return LuminaFailure( "Lumina could not start its path-tracing renderer" );
    }
    Session = std::move( *OpenedSession );

    StatusSubscription = Deps.Renderer->OnStatus().Subscribe<&FLuminaModule::OnRenderStatus>( this );
    ResizeSubscription = Deps.Renderer->OnResized().Subscribe<&FLuminaModule::OnRenderResized>( this );
    LUMEN_LOG_INFO( LogLumina, "Lumina path tracer started on '{}'.", Deps.Renderer->GetDeviceDescription() );
    UpdateWindowTitle( 0ULL );
    return {};
}

void Lumen::FLuminaModule::OnBound ( Launch::IInputService &InInput ) noexcept
{
    InputSubscriptions[0] = InInput.OnMouseDown().Subscribe<&FLuminaModule::OnMouseDown>( this );
    InputSubscriptions[1] = InInput.OnMouseUp().Subscribe<&FLuminaModule::OnMouseUp>( this );
    InputSubscriptions[2] = InInput.OnMouseDoubleClick().Subscribe<&FLuminaModule::OnMouseDoubleClick>( this );
    InputSubscriptions[3] = InInput.OnMouseMove().Subscribe<&FLuminaModule::OnMouseMove>( this );
    InputSubscriptions[4] = InInput.OnMouseWheel().Subscribe<&FLuminaModule::OnMouseWheel>( this );
    InputSubscriptions[5] = InInput.OnKeyDown().Subscribe<&FLuminaModule::OnKeyDown>( this );
}

void Lumen::FLuminaModule::OnUnbound ( Launch::IInputService & ) noexcept
{
    for ( FSubscription &Subscription : InputSubscriptions )
    {
        Subscription.Reset();
    }
    bDragging = false;
}

void Lumen::FLuminaModule::OnMouseDown ( const EMouseButton::Type InButton ) noexcept
{
    if ( InButton == EMouseButton::Left )
    {
        bDragging = true;
    }
}

void Lumen::FLuminaModule::OnMouseUp ( const EMouseButton::Type InButton ) noexcept
{
    if ( InButton == EMouseButton::Left )
    {
        bDragging = false;
    }
}

void Lumen::FLuminaModule::OnMouseDoubleClick ( const EMouseButton::Type InButton ) noexcept
{
    if ( InButton == EMouseButton::Left )
    {
        LogIngressResult( Orbit.Reset() );
    }
}

void Lumen::FLuminaModule::OnMouseMove ( const Int32 InX, const Int32 InY ) noexcept
{
    if ( bDragging )
    {
        LogIngressResult( Orbit.Drag( static_cast<Float32>( InX - LastMouseX ), static_cast<Float32>( InY - LastMouseY ) ) );
    }
    LastMouseX = InX;
    LastMouseY = InY;
}

void Lumen::FLuminaModule::OnMouseWheel ( const Int32 InDelta ) noexcept
{
    LogIngressResult( Orbit.Zoom( static_cast<Float32>( InDelta ) ) );
}

void Lumen::FLuminaModule::OnKeyDown ( const EKeys::Type InKey, const Bool bIsRepeated ) noexcept
{
    if ( InKey == EKeys::R and not bIsRepeated )
    {
        LogIngressResult( Orbit.Reset() );
    }
}

void Lumen::FLuminaModule::OnRenderStatus ( const FRenderFrameStatus &InStatus ) noexcept
{
    UpdateWindowTitle( InStatus.ExtensionFrameCount );
}

void Lumen::FLuminaModule::OnRenderResized ( const Maths::FVec2i InExtent ) noexcept
{
    if ( InExtent.X > 0 and InExtent.Y > 0 )
    {
        LogIngressResult( Orbit.Resize( static_cast<Float32>( InExtent.X ) / static_cast<Float32>( InExtent.Y ) ) );
    }
}

void Lumen::FLuminaModule::UpdateWindowTitle ( const UInt64 InSampleCount ) noexcept
{
    Launch::IWindowService *const Window = Deps.Window.Get();
    if ( Window == nullptr or ( LastTitleSampleCount and *LastTitleSampleCount == InSampleCount ) )
    {
        return;
    }

    AnsiChar Title[96]         = "Lumina — Path Tracer | Samples: ";
    constexpr USize PrefixSize = sizeof( "Lumina — Path Tracer | Samples: " ) - 1ULL;
    const auto Converted       = std::to_chars( Title + PrefixSize, Title + sizeof( Title ) - 1ULL, InSampleCount );
    if ( Converted.ec != std::errc{} )
    {
        return;
    }
    *Converted.ptr = '\0';
    LastTitleSampleCount.Emplace( InSampleCount );
    Window->SetTitle( Title );
}

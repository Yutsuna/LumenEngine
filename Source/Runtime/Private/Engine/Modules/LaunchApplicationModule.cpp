/**
 * @file LaunchApplicationModule.cpp
 * @brief Platform application ownership and delegate-based input dispatch.
 */

#include <Core/CoreDefinitions.hpp>
#include <Engine/LaunchEngineLoop.hpp>
#include <Engine/Modules/LaunchApplicationModule.hpp>
#include <Generic/GenericApplication.hpp>
#include <Generic/GenericWindow.hpp>

#if defined( LUMEN_PLATFORM_LINUX )
    #include <Linux/LinuxApplication.hpp>
#elif defined( LUMEN_PLATFORM_WINDOWS )
    #include <Windows/WindowsApplication.hpp>
#endif

LUMEN_REGISTER_MODULE( Lumen::Launch::FLaunchApplicationModule )

/**
 * Public
 */

Lumen::Launch::FLaunchMessageHandler::FLaunchMessageHandler ( FLaunchApplicationModule &InOwner ) noexcept : Owner( &InOwner )
{
    /* */
}

void Lumen::Launch::FLaunchMessageHandler::OnRequestExit () noexcept
{
    FLaunchEngineLoop::RequestExit();
}

void Lumen::Launch::FLaunchMessageHandler::OnQuit () noexcept
{
    FLaunchEngineLoop::RequestExit();
}

void Lumen::Launch::FLaunchMessageHandler::OnWindowResized ( const TSharedRef<FGenericWindow> &InWindow ) noexcept
{
    if ( Owner != nullptr )
    {
        Owner->WindowEvents.Broadcast( *InWindow );
    }
}

void Lumen::Launch::FLaunchMessageHandler::OnKeyDown ( const EKeys::Type InKey, const Bool bIsRepeated ) noexcept
{
    if ( InKey == EKeys::Escape )
    {
        FLaunchEngineLoop::RequestExit();
    }
    if ( Owner != nullptr )
    {
        Owner->KeyDown.Broadcast( InKey, bIsRepeated );
    }
}

void Lumen::Launch::FLaunchMessageHandler::OnKeyUp ( const EKeys::Type InKey, const Bool bIsRepeated ) noexcept
{
    Owner->KeyUp.Broadcast( InKey, bIsRepeated );
}

void Lumen::Launch::FLaunchMessageHandler::OnMouseDown ( const EMouseButton::Type InMouseButton ) noexcept
{
    Owner->MouseDown.Broadcast( InMouseButton );
}

void Lumen::Launch::FLaunchMessageHandler::OnMouseUp ( const EMouseButton::Type InMouseButton ) noexcept
{
    Owner->MouseUp.Broadcast( InMouseButton );
}

void Lumen::Launch::FLaunchMessageHandler::OnMouseDoubleClick ( const EMouseButton::Type InMouseButton ) noexcept
{
    Owner->MouseDoubleClick.Broadcast( InMouseButton );
}

void Lumen::Launch::FLaunchMessageHandler::OnMouseMove ( const Int32 InX, const Int32 InY ) noexcept
{
    Owner->MouseMove.Broadcast( InX, InY );
}

void Lumen::Launch::FLaunchMessageHandler::OnMouseWheel ( const Int32 InDelta ) noexcept
{
    Owner->MouseWheel.Broadcast( InDelta );
}

Lumen::Bool Lumen::Launch::FLaunchApplicationModule::IsEnabled ( const FLaunchEngineConfig &InConfig ) noexcept
{
    return not InConfig.bHeadless;
}

Lumen::Launch::TLaunchResult<void> Lumen::Launch::FLaunchApplicationModule::Initialize () noexcept
{
#if defined( LUMEN_PLATFORM_LINUX )
    Application = FLinuxApplication::MakeLinuxApplication();

#elif defined( LUMEN_PLATFORM_WINDOWS )
    Application = FWindowsApplication::MakeWindowsApplication();

#else
    return LaunchFailure( ELaunchStage::Init, ELaunchErrorCode::ModuleCreationFailed,
                          "No platform application implementation for this target" );

#endif
    if ( not Application.IsValid() )
    {
        return LaunchFailure( ELaunchStage::Init, ELaunchErrorCode::ModuleCreationFailed,
                              "Failed to create platform application" );
    }

    MessageHandler.Emplace( MakeShared<FLaunchMessageHandler>( *this ) );
    Application->SetMessageHandler( *MessageHandler );
    return {};
}

Lumen::Launch::FLaunchApplicationModule::~FLaunchApplicationModule () noexcept
{
    if ( Application.IsValid() )
    {
        Application->Shutdown();
        Application.Reset();
    }

    MessageHandler.Reset();
}

void Lumen::Launch::FLaunchApplicationModule::Tick ( const Float64 InDeltaSeconds, const Float64 LUMEN_UNUSED InAlpha ) noexcept
{
    if ( Application.IsValid() )
    {
        Application->PumpMessages( InDeltaSeconds );
    }
}

Lumen::Launch::IInputService::FKeyEvent &Lumen::Launch::FLaunchApplicationModule::OnKeyDown () noexcept
{
    return KeyDown;
}

Lumen::Launch::IInputService::FKeyEvent &Lumen::Launch::FLaunchApplicationModule::OnKeyUp () noexcept
{
    return KeyUp;
}

Lumen::Launch::IInputService::FMouseButtonEvent &Lumen::Launch::FLaunchApplicationModule::OnMouseDown () noexcept
{
    return MouseDown;
}

Lumen::Launch::IInputService::FMouseButtonEvent &Lumen::Launch::FLaunchApplicationModule::OnMouseUp () noexcept
{
    return MouseUp;
}

Lumen::Launch::IInputService::FMouseButtonEvent &Lumen::Launch::FLaunchApplicationModule::OnMouseDoubleClick () noexcept
{
    return MouseDoubleClick;
}

Lumen::Launch::IInputService::FMouseMoveEvent &Lumen::Launch::FLaunchApplicationModule::OnMouseMove () noexcept
{
    return MouseMove;
}

Lumen::Launch::IInputService::FMouseWheelEvent &Lumen::Launch::FLaunchApplicationModule::OnMouseWheel () noexcept
{
    return MouseWheel;
}

Lumen::FSubscription Lumen::Launch::FLaunchApplicationModule::RegisterWindowEventSink ( IWindowEventSink &InSink ) noexcept
{
    return WindowEvents.Subscribe<&IWindowEventSink::OnWindowResized>( &InSink );
}

/**
 * @file EngineApplicationModule.cpp
 * @brief Native application ownership and platform-message translation.
 */

#include <Engine/Modules/EngineApplicationModule.hpp>

#include <Core/CoreDefinitions.hpp>
#include <Generic/GenericApplication.hpp>
#include <Generic/GenericWindow.hpp>
#include <Services/InputService.hpp>

#if defined( LUMEN_PLATFORM_LINUX )
    #include <Linux/LinuxApplication.hpp>
#elif defined( LUMEN_PLATFORM_WINDOWS )
    #include <Windows/WindowsApplication.hpp>
#endif

/**
 * FEngineMessageHandler
 */

Lumen::Runtime::FEngineMessageHandler::FEngineMessageHandler ( FEngineApplicationModule &InOwner ) noexcept : Owner( &InOwner )
{
    /* */
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnRequestExit () noexcept
{
    Owner->Publish( Topics::Engine::ExitRequested, FBusExitRequested{} );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnQuit () noexcept
{
    Owner->Publish( Topics::Engine::ExitRequested, FBusExitRequested{} );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnWindowResized ( const TSharedRef<FGenericWindow> &InWindow ) noexcept
{
    const FGenericWindow *Window = InWindow.Get();
    Owner->Publish( Topics::NativeWindow::Resized, Window );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnKeyDown ( const EKeys::Type InKey, const Bool bIsRepeated ) noexcept
{
    if ( InKey == EKeys::Escape )
    {
        Owner->Publish( Topics::Engine::ExitRequested, FBusExitRequested{} );
    }
    Owner->Publish( Topics::Input::KeyDown, FInputKeyDown{ .Key = InKey, .bIsRepeated = bIsRepeated } );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnKeyUp ( const EKeys::Type InKey, const Bool bIsRepeated ) noexcept
{
    Owner->Publish( Topics::Input::KeyUp, FInputKeyUp{ .Key = InKey, .bIsRepeated = bIsRepeated } );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnMouseDown ( const EMouseButton::Type InMouseButton ) noexcept
{
    Owner->Publish( Topics::Input::MouseDown, FInputMouseDown{ InMouseButton } );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnMouseUp ( const EMouseButton::Type InMouseButton ) noexcept
{
    Owner->Publish( Topics::Input::MouseUp, FInputMouseUp{ InMouseButton } );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnMouseDoubleClick ( const EMouseButton::Type InMouseButton ) noexcept
{
    Owner->Publish( Topics::Input::MouseDoubleClick, FInputMouseDoubleClick{ InMouseButton } );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnMouseMove ( const Int32 InX, const Int32 InY ) noexcept
{
    Owner->Publish( Topics::Input::MouseMove, FInputMouseMove{ InX, InY } );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnMouseWheel ( const Int32 InDelta ) noexcept
{
    Owner->Publish( Topics::Input::MouseWheel, FInputMouseWheel{ InDelta } );
}

/**
 * FEngineApplicationModule
 */

/**
 * Public
 */

Lumen::Runtime::FEngineApplicationModule::FEngineApplicationModule ( FEngineBus &InBus ) noexcept
    : FEngineModule( InBus, "Application" )
{
    /* */
}

/* */

Lumen::Runtime::FEngineApplicationModule::~FEngineApplicationModule () noexcept
{
    OnStop();
}

/* */

Lumen::Bool Lumen::Runtime::FEngineApplicationModule::IsEnabled ( const FEngineConfig &InConfig ) noexcept
{
    return not InConfig.RuntimeConfig.bHeadless;
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineApplicationModule::OnStart () noexcept
{

    /**
     * INFO: Advertise Inputs topics to the bus.
     */

    Advertise( Topics::Engine::ExitRequested );
    Advertise( Topics::NativeWindow::Resized );
    Advertise( Topics::Input::KeyDown );
    Advertise( Topics::Input::KeyUp );
    Advertise( Topics::Input::MouseDown );
    Advertise( Topics::Input::MouseUp );
    Advertise( Topics::Input::MouseDoubleClick );
    Advertise( Topics::Input::MouseMove );
    Advertise( Topics::Input::MouseWheel );

    /**
     * INFO: Respond to Native Window Create requests from the bus.
     */

    Respond( Topics::NativeWindow::Create, this, &FEngineApplicationModule::OnCreateNativeWindow );

    /**
     * INFO: Subscribe to Frame Input events from the bus.
     */

    Subscribe<&FEngineApplicationModule::OnTickInput>( Topics::Frame::Input, this );

#if defined( LUMEN_PLATFORM_LINUX )
    Application = FLinuxApplication::MakeLinuxApplication();
#elif defined( LUMEN_PLATFORM_WINDOWS )
    Application = FWindowsApplication::MakeWindowsApplication();
#else
    return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::PlatformInitializationFailed,
                           "No native application implementation exists for this platform." );
#endif

    /**
     * INFO: Initialize the native application.
     */

    if ( not Application.IsValid() ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::PlatformInitializationFailed,
                               "Failed to create the native application." );
    }

    /**
     * INFO: Set the message handler for the native application.
     */

    MessageHandler.Emplace( MakeShared<FEngineMessageHandler>( *this ) );
    Application->SetMessageHandler( *MessageHandler );
    return {};
}

/* */

void Lumen::Runtime::FEngineApplicationModule::OnStop () noexcept
{
    if ( Application.IsValid() )
    {
        Application->SetMessageHandler( MakeShared<FGenericApplicationMessageHandler>() );
        MessageHandler.Reset();
        Application->Shutdown();
        Application.Reset();
        GPlatformApplication.Reset();
    }
    else
    {
        MessageHandler.Reset();
    }

    FEngineModule::OnStop();
}

/**
 * Private
 */

void Lumen::Runtime::FEngineApplicationModule::OnTickInput ( const FBusFrameTick &InTick ) noexcept
{
    if ( Application.IsValid() ) [[likely]]
    {
        Application->PumpMessages( InTick.DeltaSeconds );
    }
}

/* */

Lumen::TSharedPtr<Lumen::FGenericWindow> Lumen::Runtime::FEngineApplicationModule::OnCreateNativeWindow (
    const TSharedRef<FGenericWindowDescription> &InDescription ) noexcept
{
    if ( not Application.IsValid() ) [[unlikely]]
    {
        return {};
    }

    /**
     * INFO: Allocate and initialize the Native OS Window
     */

    TSharedRef<FGenericWindow> Window = Application->MakeWindow();
    Application->InitializeWindow( Window, InDescription, nullptr, true );

    /**
     * INFO: Destroy if the Window fails to initialize.
     */

    if ( not Window->GetNativeHandles().HasValue() ) [[unlikely]]
    {
        Window->Destroy();
        return {};
    }
    return { Window };
}

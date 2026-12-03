/**
 * @file EngineApplicationModule.cpp
 * @brief Implementation of the EngineApplicationModule.
 */

#include <Engine/Modules/EngineApplicationModule.hpp>

/**
 * Engine Message Handler
 */

Lumen::Runtime::FEngineMessageHandler::FEngineMessageHandler ( FEngineApplicationModule &InOwner ) noexcept : Owner( &InOwner )
{
    /* */
}

void Lumen::Runtime::FEngineMessageHandler::OnRequestExit () noexcept
{
    Owner->Publish( Topics::Engine::ExitRequested, FBusExitRequested{} );
}

void Lumen::Runtime::FEngineMessageHandler::OnQuit () noexcept
{
    Owner->Publish( Topics::Engine::ExitRequested, FBusExitRequested{} );
}

void Lumen::Runtime::FEngineMessageHandler::OnWindowResized ( const TSharedRef<FGenericWindow> &InWindow ) noexcept
{
    Owner->Publish( Topics::NativeWindow::Resized, FNativeWindowResized{ &InWindow.Get() } );
}

void Lumen::Runtime::FEngineMessageHandler::OnKeyDown ( EKeys::Type InKey, Bool bIsRepeated ) noexcept
{
    Owner->Publish( Topics::Input::KeyDown, FInputKeyDown{ InKey, bIsRepeated } );
}

void Lumen::Runtime::FEngineMessageHandler::OnKeyUp ( EKeys::Type InKey, Bool bIsRepeated ) noexcept
{
    Owner->Publish( Topics::Input::KeyUp, FInputKeyUp{ InKey, bIsRepeated } );
}

void Lumen::Runtime::FEngineMessageHandler::OnMouseDown ( EMouseButton::Type InMouseButton ) noexcept
{
    Owner->Publish( Topics::Input::MouseDown, FInputMouseDown{ InMouseButton } );
}

void Lumen::Runtime::FEngineMessageHandler::OnMouseUp ( EMouseButton::Type InMouseButton ) noexcept
{
    Owner->Publish( Topics::Input::MouseUp, FInputMouseUp{ InMouseButton } );
}

void Lumen::Runtime::FEngineMessageHandler::OnMouseDoubleClick ( EMouseButton::Type InMouseButton ) noexcept
{
    Owner->Publish( Topics::Input::MouseDoubleClick, FInputMouseDoubleClick{ InMouseButton } );
}

void Lumen::Runtime::FEngineMessageHandler::OnMouseMove ( Int32 InX, Int32 InY ) noexcept
{
    Owner->Publish( Topics::Input::MouseMove, FInputMouseMove{ InX, InY } );
}

void Lumen::Runtime::FEngineMessageHandler::OnMouseWheel ( Int32 InDelta ) noexcept
{
    Owner->Publish( Topics::Input::MouseWheel, FInputMouseWheel{ InDelta } );
}

/**
 * Engine Application Module
 */

Lumen::Runtime::FEngineApplicationModule::FEngineApplicationModule ( FEngineBus &InBus ) noexcept
    : FEngineModule( InBus, "Application" )
{
    /* */
}
Lumen::Runtime::FEngineApplicationModule::~FEngineApplicationModule () noexcept
{
    OnStop();
}

Bool Lumen::Runtime::FEngineApplicationModule::IsEnabled ( const Launch::FLaunchEngineConfig &InConfig ) noexcept
{
    return not InConfig.bHeadless;
}

TRuntimeResult<void> Lumen::Runtime::FEngineApplicationModule::OnStart () noexcept
{
    Advertise( Topics::Engine::ExitRequested );
    Advertise( Topics::NativeWindow::Resized );
    Advertise( Topics::Input::KeyDown );
    Advertise( Topics::Input::KeyUp );
    Advertise( Topics::Input::MouseDown );
    Advertise( Topics::Input::MouseUp );
    Advertise( Topics::Input::MouseDoubleClick );
    Advertise( Topics::Input::MouseMove );
    Advertise( Topics::Input::MouseWheel );
    Respond( Topics::NativeWindow::Create, this, &FEngineApplicationModule::OnCreateNativeWindow );
    Subscribe( Topics::Frame::Input, this, &FEngineApplicationModule::OnTickInput );

    /** Backend: create FGenericApplication + MessageHandler */
    return {};
}

void Lumen::Runtime::FEngineApplicationModule::OnStop () noexcept
{
    MessageHandler.Reset();
    Application.Reset();
    FEngineModule::OnStop();
}

void Lumen::Runtime::FEngineApplicationModule::OnTickInput ( const FBusFrameTick &InTick ) noexcept
{
    if ( Application.IsValid() ) [[likely]]
    {
        Application->PumpMessages( InTick.DeltaSeconds ); /** Backend: FGenericApplication. */
    }
}

Lumen::TSharedPtr<Lumen::FGenericWindow>
Lumen::Runtime::FEngineApplicationModule::OnCreateNativeWindow ( const FNativeWindowDesc &InDesc ) noexcept
{
    /** Backend: Application->CreateWindow( InDesc.Title, InDesc.Extent ). */
    return {};
}

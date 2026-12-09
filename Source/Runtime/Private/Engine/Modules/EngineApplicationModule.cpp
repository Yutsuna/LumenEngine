/**
 * @file EngineApplicationModule.cpp
 * @brief Native application ownership and platform-message translation.
 */

#include <Engine/Modules/EngineApplicationModule.hpp>

#include <Core/CoreDefinitions.hpp>
#include <Generic/GenericApplication.hpp>
#include <Generic/GenericWindow.hpp>
#include <Maths/Scalar.hpp>
#include <Services/InputService.hpp>

#include <limits>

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
    Owner->Send( Topics::Engine::ExitRequested, FBusExitRequested{} );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnQuit () noexcept
{
    OnRequestExit();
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
        Owner->Send( Topics::Engine::ExitRequested, FBusExitRequested{} );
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
    /**
     * INFO: The provider owns the absolute-position history, so published deltas are raw and unscaled;
     *       the first move only establishes the baseline and reports a zero delta. Consumers apply their
     *       own sensitivity to the deltas.
     */
    Int32 DeltaX = 0;
    Int32 DeltaY = 0;
    if ( bHasLastMousePosition )
    {
        /**
         * INFO: Compute in 64-bit and saturate: platform coordinates are `Int32`, and a plain `Int32`
         *       subtraction could overflow (undefined behavior) at extreme positions.
         */
        const Int64 DeltaXWide = static_cast<Int64>( InX ) - static_cast<Int64>( LastMouseX );
        const Int64 DeltaYWide = static_cast<Int64>( InY ) - static_cast<Int64>( LastMouseY );
        DeltaX = static_cast<Int32>( Lumen::Maths::Clamp( DeltaXWide, static_cast<Int64>( std::numeric_limits<Int32>::min() ),
                                                          static_cast<Int64>( std::numeric_limits<Int32>::max() ) ) );
        DeltaY = static_cast<Int32>( Lumen::Maths::Clamp( DeltaYWide, static_cast<Int64>( std::numeric_limits<Int32>::min() ),
                                                          static_cast<Int64>( std::numeric_limits<Int32>::max() ) ) );
    }
    LastMouseX            = InX;
    LastMouseY            = InY;
    bHasLastMousePosition = true;
    Owner->Publish( Topics::Input::MouseMove, FInputMouseMove{ .X = InX, .Y = InY, .DeltaX = DeltaX, .DeltaY = DeltaY } );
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

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineApplicationModule::OnStartImpl () noexcept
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

    Subscribe( Topics::Frame::Input, this, &FEngineApplicationModule::OnTickInput );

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

void Lumen::Runtime::FEngineApplicationModule::OnStopImpl () noexcept
{
    if ( Application.IsValid() )
    {
        Application->SetMessageHandler( MakeShared<FGenericApplicationMessageHandler>() );
        Application->Shutdown();
        Application.Reset();
        GPlatformApplication.Reset();
    }
    MessageHandler.Reset();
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
    const FBusRequestContext &, const TSharedRef<FGenericWindowDescription> &InDescription ) noexcept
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

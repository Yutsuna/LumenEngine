/**
 * @file EngineApplicationModule.cpp
 * @brief Native application ownership and platform-message translation.
 */

#include <Engine/Modules/EngineApplicationModule.hpp>

#include <Algo/Any.hpp>
#include <Algo/ForEach.hpp>

#include <Core/CoreDefinitions.hpp>
#include <Generic/GenericApplication.hpp>
#include <Generic/GenericWindow.hpp>
#include <Maths/Scalar.hpp>
#include <Services/InputService.hpp>

#include <limits>
#include <utility>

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

void Lumen::Runtime::FEngineMessageHandler::OnWindowMetricsChanged ( const TSharedRef<FGenericWindow> &InWindow ) noexcept
{
    const FGenericWindow *Window = InWindow.Get();
    Owner->Publish( Topics::NativeWindow::MetricsChanged, Window );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnKeyDown ( const FGenericKeyEvent &InEvent ) noexcept
{
    const EKeys::Type Key = InEvent.Key;

    /**
     * INFO: Press edge only: the capture holder may release on an Escape press, and the
     *       repeats of that still-held key must not quit the engine.
     */
    if ( Key == EKeys::Escape and not InEvent.bIsRepeated and not bInputCaptured )
    {
        Owner->Send( Topics::Engine::ExitRequested, FBusExitRequested{} );
    }

    /**
     * INFO: Only the press edge enters the held set: repeats are published raw for consumers that
     *       care, but must never double-track a key (focus synthesis would release it twice).
     */
    if ( not InEvent.bIsRepeated and not Algo::AnyOf( PressedKeys, [Key] ( const FGenericKeyEvent &InPressed ) noexcept -> Bool
    {
        return InPressed.Key == Key;
    } ) )
    {
        PressedKeys.push_back( InEvent );
    }
    Owner->Publish( Topics::Input::KeyDown, FInputKeyDown{ .Key         = Key,
                                                           .PhysicalKey = InEvent.PhysicalKey,
                                                           .Modifiers   = InEvent.Modifiers,
                                                           .bIsRepeated = InEvent.bIsRepeated } );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnKeyUp ( const FGenericKeyEvent &InEvent ) noexcept
{
    /**
     * INFO: Erasure needs the index, which Algo does not hand back (core-abstractions §5.2): one
     *       manual pass over a press-ordered set that stays tiny.
     */
    for ( USize Index = 0ULL; Index < PressedKeys.size(); ++Index )
    {
        if ( PressedKeys[Index].Key == InEvent.Key )
        {
            PressedKeys.erase( PressedKeys.begin() + static_cast<ISize>( Index ) );
            break;
        }
    }
    Owner->Publish( Topics::Input::KeyUp, FInputKeyUp{ .Key         = InEvent.Key,
                                                       .PhysicalKey = InEvent.PhysicalKey,
                                                       .Modifiers   = InEvent.Modifiers,
                                                       .bIsRepeated = InEvent.bIsRepeated } );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnTextInput ( const UInt32 InCodePoint ) noexcept
{
    Owner->Publish( Topics::Input::Text, FInputText{ .CodePoint = InCodePoint } );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::SetInputCaptured ( const Bool bInCaptured ) noexcept
{
    bInputCaptured = bInCaptured;
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnMouseDown ( const EMouseButton::Type InMouseButton ) noexcept
{
    if ( not Algo::AnyOf( PressedButtons, [InMouseButton] ( const EMouseButton::Type InPressed ) noexcept -> Bool
    {
        return InPressed == InMouseButton;
    } ) )
    {
        PressedButtons.push_back( InMouseButton );
    }
    Owner->Publish( Topics::Input::MouseDown, FInputMouseDown{ InMouseButton } );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnMouseUp ( const EMouseButton::Type InMouseButton ) noexcept
{
    for ( USize Index = 0ULL; Index < PressedButtons.size(); ++Index )
    {
        if ( PressedButtons[Index] == InMouseButton )
        {
            PressedButtons.erase( PressedButtons.begin() + static_cast<ISize>( Index ) );
            break;
        }
    }
    Owner->Publish( Topics::Input::MouseUp, FInputMouseUp{ InMouseButton } );
}

/* */

void Lumen::Runtime::FEngineMessageHandler::OnWindowFocusChanged ( const TSharedRef<FGenericWindow> &,
                                                                   const Bool bFocused ) noexcept
{
    if ( bFocused )
    {
        Owner->Publish( Topics::Input::FocusChanged, FInputFocusChanged{ .bFocused = true } );
        return;
    }

    /**
     * INFO: The platform will deliver no KeyUp/MouseUp for inputs held across the loss, so the
     *       provider synthesizes them in press order: every raw consumer stays consistent,
     *       axes recompute to zero from the releases, and a later physical release is an
     *       idempotent no-op in the (now empty) held set. FocusChanged comes last. Both sets
     *       are snapshotted and cleared before any publish: a subscriber may stop this module
     *       mid-synthesis, destroying this handler under the loop.
     */
    TVector<FGenericKeyEvent> ReleasedKeys      = std::move( PressedKeys );
    TVector<EMouseButton::Type> ReleasedButtons = std::move( PressedButtons );
    PressedKeys.clear();
    PressedButtons.clear();
    bHasLastMousePosition = false;

    /**
     * INFO: Owner is hoisted before the loop: a subscriber may stop the Application module
     *       mid-synthesis, destroying this handler: the remaining publishes must not read
     *       through the freed `this`.
     */
    FEngineApplicationModule *const PublishingOwner = Owner;
    Algo::ForEach( ReleasedKeys, [PublishingOwner] ( const FGenericKeyEvent &InPressed ) noexcept
    {
        PublishingOwner->Publish( Topics::Input::KeyUp,
                                  FInputKeyUp{ .Key = InPressed.Key, .PhysicalKey = InPressed.PhysicalKey } );
    } );
    Algo::ForEach( ReleasedButtons, [PublishingOwner] ( const EMouseButton::Type InButton ) noexcept
    {
        PublishingOwner->Publish( Topics::Input::MouseUp, FInputMouseUp{ .Button = InButton } );
    } );
    PublishingOwner->Publish( Topics::Input::FocusChanged, FInputFocusChanged{ .bFocused = false } );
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
    Advertise( Topics::NativeWindow::MetricsChanged );
    Advertise( Topics::Input::KeyDown );
    Advertise( Topics::Input::KeyUp );
    Advertise( Topics::Input::Text );
    Advertise( Topics::Input::MouseDown );
    Advertise( Topics::Input::MouseUp );
    Advertise( Topics::Input::MouseDoubleClick );
    Advertise( Topics::Input::MouseMove );
    Advertise( Topics::Input::MouseWheel );
    Advertise( Topics::Input::FocusChanged );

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

    /**
     * INFO: Subscribed last: the retained replay needs the application and handler above.
     *       Optional, since a manual composition may run without the Input provider.
     */
    Subscribe( Topics::Input::CaptureChanged, this, &FEngineApplicationModule::OnCaptureChanged, EBusTopicNeed::Optional );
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

void Lumen::Runtime::FEngineApplicationModule::OnCaptureChanged ( const FInputCaptureState &InState ) noexcept
{
    if ( Application.IsValid() and MessageHandler.HasValue() ) [[likely]]
    {
        Application->SetTextInputEnabled( InState.bCaptured );
        ( *MessageHandler )->SetInputCaptured( InState.bCaptured );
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

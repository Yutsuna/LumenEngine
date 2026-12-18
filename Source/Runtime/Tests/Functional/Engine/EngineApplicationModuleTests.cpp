/**
 * @file EngineApplicationModuleTests.cpp
 * @brief Functional tests for the native message handler's input translation.
 */

#include <Core/CoreDefinitions.hpp>
#include <Engine/Modules/EngineApplicationModule.hpp>
#include <Engine/Modules/EngineInputModule.hpp>
#include <Generic/GenericWindow.hpp>
#include <Services/InputService.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

#if defined( LUMEN_PLATFORM_WINDOWS )
    #include <Windows/WindowsApplication.hpp>
#endif

namespace Lumen
{

namespace
{
    struct FMouseMoveRecorder final
    {
        TVector<FInputMouseMove> Events;

        void OnMouseMove ( const FInputMouseMove &InEvent ) noexcept
        {
            Events.push_back( InEvent );
        }
    };

    struct FReleaseRecorder final
    {
        TVector<EKeys::Type> KeyUps;
        TVector<EMouseButton::Type> MouseUps;
        TVector<Bool> FocusValues;

        void OnKeyUp ( const FInputKeyUp &InEvent ) noexcept
        {
            KeyUps.push_back( InEvent.Key );
        }

        void OnMouseUp ( const FInputMouseUp &InEvent ) noexcept
        {
            MouseUps.push_back( InEvent.Button );
        }

        void OnFocusChanged ( const FInputFocusChanged &InEvent ) noexcept
        {
            FocusValues.push_back( InEvent.bFocused );
        }
    };
} // namespace

LUMEN_TEST( FEngineMessageHandler_WindowMetrics, PublishesMetricsChanged )
{
    struct FMetricsChangeRecorder final
    {
        void OnChanged ( const FGenericWindow *const & ) noexcept
        {
            ++Count;
        }

        UInt32 Count = 0U;
    };

    Runtime::FEngineBus Bus;
    Runtime::FEngineApplicationModule Module{ Bus };
    Bus.Advertise( Topics::NativeWindow::MetricsChanged, "Test" );
    FMetricsChangeRecorder Recorder;
    FSubscription Subscription =
        Bus.Subscribe<&FMetricsChangeRecorder::OnChanged>( Topics::NativeWindow::MetricsChanged, &Recorder, "Test" );
    static_cast<void>( Subscription );

    Runtime::FEngineMessageHandler Handler{ Module };
    const TSharedRef<FGenericWindow> Window = MakeShared<FGenericWindow>();
    Handler.OnWindowMetricsChanged( Window );
    LUMEN_CHECK_EQ( Recorder.Count, 1U );
}

LUMEN_TEST( FEngineMessageHandler_MouseMove, PublishesRawDeltasFromProviderHistory )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineApplicationModule Module{ Bus };
    Bus.Advertise( Topics::Input::MouseMove, "Test" );

    FMouseMoveRecorder Recorder;
    FSubscription Subscription = Bus.Subscribe<&FMouseMoveRecorder::OnMouseMove>( Topics::Input::MouseMove, &Recorder, "Test" );
    Runtime::FEngineMessageHandler Handler{ Module };

    Handler.OnMouseMove( 100, 100 );
    Handler.OnMouseMove( 110, 90 );
    Handler.OnMouseMove( 110, 90 );

    LUMEN_CHECK_EQ( Recorder.Events.size(), 3ULL );

    /**
     * INFO: The first move only establishes the provider's position baseline, so its delta is zero
     *       instead of a jump from an arbitrary origin.
     */
    LUMEN_CHECK_EQ( Recorder.Events[0].X, 100 );
    LUMEN_CHECK_EQ( Recorder.Events[0].Y, 100 );
    LUMEN_CHECK_EQ( Recorder.Events[0].DeltaX, 0 );
    LUMEN_CHECK_EQ( Recorder.Events[0].DeltaY, 0 );

    LUMEN_CHECK_EQ( Recorder.Events[1].DeltaX, 10 );
    LUMEN_CHECK_EQ( Recorder.Events[1].DeltaY, -10 );

    LUMEN_CHECK_EQ( Recorder.Events[2].DeltaX, 0 );
    LUMEN_CHECK_EQ( Recorder.Events[2].DeltaY, 0 );
}

LUMEN_TEST( FEngineMessageHandler_Focus, LossReleasesHeldInputsSyntheticallyThenPublishesFocus )
{
    /**
     * INFO: The platform delivers no releases for inputs held across a focus loss: the provider
     *       synthesizes them in press order, clears its held set, then publishes FocusChanged.
     *       Key repeats never double-track an edge.
     */

    Runtime::FEngineBus Bus;
    Runtime::FEngineApplicationModule Module{ Bus };
    Bus.Advertise( Topics::Input::KeyUp, "Test" );
    Bus.Advertise( Topics::Input::MouseUp, "Test" );
    Bus.Advertise( Topics::Input::FocusChanged, "Test" );

    FReleaseRecorder Recorder;
    FSubscription KeySubscription   = Bus.Subscribe<&FReleaseRecorder::OnKeyUp>( Topics::Input::KeyUp, &Recorder, "Test" );
    FSubscription MouseSubscription = Bus.Subscribe<&FReleaseRecorder::OnMouseUp>( Topics::Input::MouseUp, &Recorder, "Test" );
    FSubscription FocusSubscription =
        Bus.Subscribe<&FReleaseRecorder::OnFocusChanged>( Topics::Input::FocusChanged, &Recorder, "Test" );
    static_cast<void>( KeySubscription );
    static_cast<void>( MouseSubscription );
    static_cast<void>( FocusSubscription );

    Runtime::FEngineMessageHandler Handler{ Module };
    const TSharedRef<FGenericWindow> Window = MakeShared<FGenericWindow>();

    Handler.OnKeyDown( { .Key = EKeys::A } );
    Handler.OnKeyDown( { .Key = EKeys::A, .bIsRepeated = true } );
    Handler.OnKeyDown( { .Key = EKeys::Left } );
    Handler.OnMouseDown( EMouseButton::Left );
    Handler.OnWindowFocusChanged( Window, false );

    LUMEN_CHECK_EQ( Recorder.KeyUps.size(), 2ULL );
    LUMEN_CHECK_EQ( Recorder.KeyUps[0ULL], EKeys::A );
    LUMEN_CHECK_EQ( Recorder.KeyUps[1ULL], EKeys::Left );
    LUMEN_CHECK_EQ( Recorder.MouseUps.size(), 1ULL );
    LUMEN_CHECK_EQ( Recorder.MouseUps[0ULL], EMouseButton::Left );
    LUMEN_CHECK_EQ( Recorder.FocusValues.size(), 1ULL );
    LUMEN_CHECK_FALSE( Recorder.FocusValues[0ULL] );

    /**
     * INFO: A physical release arriving after the synthetic one is idempotent: the held set is
     *       already empty, and the raw event still flows to subscribers exactly once here.
     */
    Handler.OnKeyUp( { .Key = EKeys::A } );
    LUMEN_CHECK_EQ( Recorder.KeyUps.size(), 3ULL );
    LUMEN_CHECK_EQ( Recorder.KeyUps[2ULL], EKeys::A );

    Handler.OnWindowFocusChanged( Window, false );
    LUMEN_CHECK_EQ( Recorder.KeyUps.size(), 3ULL );
    LUMEN_CHECK_EQ( Recorder.MouseUps.size(), 1ULL );
    LUMEN_CHECK_EQ( Recorder.FocusValues.size(), 2ULL );
    LUMEN_CHECK_FALSE( Recorder.FocusValues[1ULL] );
}

LUMEN_TEST( FEngineMessageHandler_Focus, RegainPublishesOnlyFocusChanged )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineApplicationModule Module{ Bus };
    Bus.Advertise( Topics::Input::KeyUp, "Test" );
    Bus.Advertise( Topics::Input::MouseUp, "Test" );
    Bus.Advertise( Topics::Input::FocusChanged, "Test" );

    FReleaseRecorder Recorder;
    FSubscription KeySubscription   = Bus.Subscribe<&FReleaseRecorder::OnKeyUp>( Topics::Input::KeyUp, &Recorder, "Test" );
    FSubscription MouseSubscription = Bus.Subscribe<&FReleaseRecorder::OnMouseUp>( Topics::Input::MouseUp, &Recorder, "Test" );
    FSubscription FocusSubscription =
        Bus.Subscribe<&FReleaseRecorder::OnFocusChanged>( Topics::Input::FocusChanged, &Recorder, "Test" );
    static_cast<void>( KeySubscription );
    static_cast<void>( MouseSubscription );
    static_cast<void>( FocusSubscription );

    Runtime::FEngineMessageHandler Handler{ Module };
    const TSharedRef<FGenericWindow> Window = MakeShared<FGenericWindow>();

    Handler.OnKeyDown( { .Key = EKeys::D } );
    Handler.OnWindowFocusChanged( Window, true );

    /**
     * INFO: Regaining focus restores nothing: no synthetic press, the held key stays held until
     *       its real release, and only the transition itself is published.
     */
    LUMEN_CHECK_TRUE( Recorder.KeyUps.empty() );
    LUMEN_CHECK_TRUE( Recorder.MouseUps.empty() );
    LUMEN_CHECK_EQ( Recorder.FocusValues.size(), 1ULL );
    LUMEN_CHECK_TRUE( Recorder.FocusValues[0ULL] );

    Handler.OnWindowFocusChanged( Window, false );
    LUMEN_CHECK_EQ( Recorder.KeyUps.size(), 1ULL );
    LUMEN_CHECK_EQ( Recorder.KeyUps[0ULL], EKeys::D );
}

LUMEN_TEST( FEngineMessageHandler_Keyboard, EscapeExitsOnlyOnAnUncapturedPress )
{
    struct FExitRecorder final
    {
        void OnExit ( const Runtime::FBusExitRequested & ) noexcept
        {
            ++Count;
        }

        UInt32 Count = 0U;
    };

    Runtime::FEngineBus Bus;
    Bus.Advertise( Topics::Engine::ExitRequested, "Test" );
    Bus.Advertise( Topics::Input::KeyDown, "Test" );
    FExitRecorder Recorder;
    FSubscription Subscription = Bus.Subscribe<&FExitRecorder::OnExit>( Topics::Engine::ExitRequested, &Recorder, "Test" );

    Runtime::FEngineApplicationModule Application{ Bus };
    Runtime::FEngineMessageHandler Handler{ Application };

    Handler.SetInputCaptured( true );
    Handler.OnKeyDown( { .Key = EKeys::Escape } );
    Handler.SetInputCaptured( false );
    Handler.OnKeyDown( { .Key = EKeys::Escape, .bIsRepeated = true } );
    LUMEN_CHECK_EQ( Recorder.Count, 0U );

    Handler.OnKeyDown( { .Key = EKeys::Escape } );
    LUMEN_CHECK_EQ( Recorder.Count, 1U );
}

LUMEN_TEST( FEngineMessageHandler_Keyboard, ForwardsPhysicalKeyModifiersAndText )
{
    struct FKeyboardRecorder final
    {
        void OnKeyDown ( const FInputKeyDown &InEvent ) noexcept
        {
            Down = InEvent;
        }

        void OnKeyUp ( const FInputKeyUp &InEvent ) noexcept
        {
            Up = InEvent;
        }

        void OnText ( const FInputText &InEvent ) noexcept
        {
            CodePoint = InEvent.CodePoint;
        }

        FInputKeyDown Down{ .Key = EKeys::Unknown };
        FInputKeyUp Up{ .Key = EKeys::Unknown };
        UInt32 CodePoint = 0U;
    };

    Runtime::FEngineBus Bus;
    Bus.Advertise( Topics::Input::KeyDown, "Test" );
    Bus.Advertise( Topics::Input::KeyUp, "Test" );
    Bus.Advertise( Topics::Input::Text, "Test" );
    Bus.Advertise( Topics::Input::FocusChanged, "Test" );
    FKeyboardRecorder Recorder;
    FSubscription DownSubscription = Bus.Subscribe<&FKeyboardRecorder::OnKeyDown>( Topics::Input::KeyDown, &Recorder, "Test" );
    FSubscription UpSubscription   = Bus.Subscribe<&FKeyboardRecorder::OnKeyUp>( Topics::Input::KeyUp, &Recorder, "Test" );
    FSubscription TextSubscription = Bus.Subscribe<&FKeyboardRecorder::OnText>( Topics::Input::Text, &Recorder, "Test" );

    Runtime::FEngineApplicationModule Application{ Bus };
    Runtime::FEngineMessageHandler Handler{ Application };

    Handler.OnKeyDown( { .Key = EKeys::A, .PhysicalKey = EKeys::Q, .Modifiers = EModifierKey::Shift } );
    LUMEN_CHECK_TRUE( Recorder.Down.PhysicalKey == EKeys::Q );
    LUMEN_CHECK_TRUE( Recorder.Down.Modifiers == EModifierKey::Shift );

    Handler.OnTextInput( 0x00B2U );
    LUMEN_CHECK_EQ( Recorder.CodePoint, 0x00B2U );

    /**
     * INFO: The release synthesized at focus loss keeps the physical key of the press.
     */
    Handler.OnWindowFocusChanged( MakeShared<FGenericWindow>(), false );
    LUMEN_CHECK_TRUE( Recorder.Up.Key == EKeys::A );
    LUMEN_CHECK_TRUE( Recorder.Up.PhysicalKey == EKeys::Q );
    LUMEN_CHECK_TRUE( Recorder.Up.Modifiers == EModifierKey::None );
}

#if defined( LUMEN_PLATFORM_WINDOWS )

LUMEN_TEST( FEngineApplicationModule_Capture, CaptureDrivesNativeTextInput )
{
    struct FCaptureClientModule final : public Runtime::FEngineModule
    {
        explicit FCaptureClientModule ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Console" )
        {
            /* */
        }

        using FEngineModule::CaptureInput;
        using FEngineModule::ReleaseInputCapture;

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            return {};
        }
    };

    struct FTextRecorder final
    {
        void OnText ( const FInputText &InEvent ) noexcept
        {
            CodePoints.push_back( InEvent.CodePoint );
        }

        TVector<UInt32> CodePoints;
    };

    /**
     * INFO: The stock composition over a real hidden window: WM_CHAR only reaches Input.Text
     *       while a module holds the capture.
     */
    Runtime::FEngineBus Bus;
    Runtime::FEngineConfig Config;
    Runtime::FEngineApplicationModule Application{ Bus };
    Runtime::FEngineInputModule Input{ Bus, Config };
    FCaptureClientModule Console{ Bus };
    LUMEN_CHECK_HAS_VALUE( Application.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Input.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Console.OnStart() );
    Bus.Advertise( Topics::Frame::Input, "Test" );

    FTextRecorder Recorder;
    FSubscription Subscription = Bus.Subscribe<&FTextRecorder::OnText>( Topics::Input::Text, &Recorder, "Test" );

    const TSharedRef<FGenericWindowDescription> Description = MakeShared<FGenericWindowDescription>();
    Description->bIsVisible                                 = false;
    const TExpected<TSharedPtr<FGenericWindow>, Runtime::EBusError> Window =
        Bus.Request( Topics::NativeWindow::Create, Description );
    LUMEN_CHECK_HAS_VALUE( Window );
    const TOptional<FNativeWindowHandles> Handles = ( *Window )->GetNativeHandles();
    LUMEN_CHECK_TRUE( Handles.HasValue() );
    HWND Handle = reinterpret_cast<HWND>( Handles->NativeWindow );

    const auto TypeAndPump = [&Bus, Handle] ( const WPARAM InCharacter )
    {
        LUMEN_CHECK_TRUE( PostMessageW( Handle, WM_CHAR, InCharacter, 0 ) != FALSE );
        Bus.Publish( Topics::Frame::Input, Runtime::FBusFrameTick{} );
    };

    TypeAndPump( 'a' );
    LUMEN_CHECK_TRUE( Recorder.CodePoints.empty() );

    LUMEN_CHECK_HAS_VALUE( Console.CaptureInput() );
    TypeAndPump( 'b' );
    LUMEN_CHECK_EQ( Recorder.CodePoints.size(), 1ULL );
    LUMEN_CHECK_EQ( Recorder.CodePoints.back(), static_cast<UInt32>( 'b' ) );

    Console.ReleaseInputCapture();
    TypeAndPump( 'c' );
    LUMEN_CHECK_EQ( Recorder.CodePoints.size(), 1ULL );
}

#endif

} // namespace Lumen

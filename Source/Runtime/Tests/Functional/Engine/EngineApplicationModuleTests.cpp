/**
 * @file EngineApplicationModuleTests.cpp
 * @brief Functional tests for the native message handler's input translation.
 */

#include <Engine/Modules/EngineApplicationModule.hpp>
#include <Generic/GenericWindow.hpp>
#include <Services/InputService.hpp>
#include <Templates/Vector.hpp>
#include <Tests/UnitTest.hpp>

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

} // namespace Lumen

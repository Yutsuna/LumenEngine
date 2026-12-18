/**
 * @file InputServiceTests.cpp
 * @brief Functional tests for named input actions: axis math, button edges, collisions and lifetime.
 */

#include <Engine/Modules/EngineApplicationModule.hpp>
#include <Engine/Modules/EngineInputModule.hpp>
#include <Generic/GenericWindow.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    inline constexpr EKeys::Type SpinLeftKeys[]  = { EKeys::Left, EKeys::A };
    inline constexpr EKeys::Type SpinRightKeys[] = { EKeys::Right, EKeys::D };
    inline constexpr EKeys::Type SpinUpKeys[]    = { EKeys::Up, EKeys::W };
    inline constexpr EKeys::Type SpinDownKeys[]  = { EKeys::Down, EKeys::S };
    inline constexpr EKeys::Type ResetKeys[]     = { EKeys::R };
    inline constexpr EKeys::Type AltRightKeys[]  = { EKeys::Right };

    inline constexpr FInputAxis2DAction SpinAction{
        .Name  = "Tests.Spin",
        .Left  = SpinLeftKeys,
        .Right = SpinRightKeys,
        .Up    = SpinUpKeys,
        .Down  = SpinDownKeys,
    };

    inline constexpr FInputAxis2DAction SpinActionNarrowRight{
        .Name  = "Tests.Spin",
        .Left  = SpinLeftKeys,
        .Right = AltRightKeys,
        .Up    = SpinUpKeys,
        .Down  = SpinDownKeys,
    };

    inline constexpr FInputButtonAction ResetAction{
        .Name = "Tests.Reset",
        .Keys = ResetKeys,
    };

    class FAxisClientModule final : public Runtime::FEngineModule
    {
    public:

        FAxisClientModule ( Runtime::FEngineBus &InBus, const FStringView InName, const FInputAxis2DAction &InAction ) noexcept
            : FEngineModule( InBus, InName ), Action( &InAction )
        {
            /* */
        }

        TVector<FInputAxis2D> Values;
        Runtime::TRuntimeResult<void> SubscribeResult{};

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            SubscribeResult = Subscribe( *Action, this, &FAxisClientModule::OnAxis );
            return {};
        }

    private:

        void OnAxis ( const FInputAxis2D &InAxis ) noexcept
        {
            Values.push_back( InAxis );
        }

        const FInputAxis2DAction *Action = nullptr;
    };

    class FButtonClientModule final : public Runtime::FEngineModule
    {
    public:

        FButtonClientModule ( Runtime::FEngineBus &InBus, const FStringView InName, const FInputButtonAction &InAction ) noexcept
            : FEngineModule( InBus, InName ), Action( &InAction )
        {
            /* */
        }

        UInt32 PressCount = 0U;
        Runtime::TRuntimeResult<void> SubscribeResult{};

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            SubscribeResult = Subscribe( *Action, this, &FButtonClientModule::OnPress );
            return {};
        }

    private:

        void OnPress () noexcept
        {
            ++PressCount;
        }

        const FInputButtonAction *Action = nullptr;
    };

    class FCaptureClientModule final : public Runtime::FEngineModule
    {
    public:

        FCaptureClientModule ( Runtime::FEngineBus &InBus, const FStringView InName ) noexcept : FEngineModule( InBus, InName )
        {
            /* */
        }

        using FEngineModule::CaptureInput;
        using FEngineModule::ReleaseInputCapture;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            return {};
        }
    };

    struct FCaptureRecorder final
    {
        void OnCaptureChanged ( const FInputCaptureState &InState ) noexcept
        {
            States.push_back( InState );
        }

        TVector<FInputCaptureState> States;
    };

    struct FInputFixture final
    {
        Runtime::FEngineBus Bus;
        Runtime::FEngineConfig Config;
        Runtime::FEngineInputModule Input{ Bus, Config };

        FInputFixture ()
        {
            LUMEN_CHECK_HAS_VALUE( Input.OnStart() );
            Bus.Advertise( Topics::Input::KeyDown, "Test" );
            Bus.Advertise( Topics::Input::KeyUp, "Test" );
        }

        void Press ( const EKeys::Type InKey, const Bool bRepeated = false ) noexcept
        {
            Bus.Publish( Topics::Input::KeyDown, FInputKeyDown{ .Key = InKey, .bIsRepeated = bRepeated } );
        }

        void Release ( const EKeys::Type InKey ) noexcept
        {
            Bus.Publish( Topics::Input::KeyUp, FInputKeyUp{ .Key = InKey, .bIsRepeated = false } );
        }
    };

    [[nodiscard]] FInputAxis2D Axis ( const Float32 InX, const Float32 InY ) noexcept
    {
        return { .X = InX, .Y = InY };
    }

} // namespace

LUMEN_TEST( FInputActions_Axis, NeutralReplayOppositesCancelDiagonalUnnormalizedRepeatsFiltered )
{
    /**
     * INFO: The neutral value replays at subscription (Latest), opposites cancel arithmetically,
     *       the diagonal is not normalized, and repeats never republish an unchanged axis.
     */

    FInputFixture Fixture;
    FAxisClientModule Client{ Fixture.Bus, "Player", SpinAction };
    LUMEN_CHECK_HAS_VALUE( Client.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Client.SubscribeResult );
    LUMEN_CHECK_EQ( Client.Values.size(), 1ULL );
    LUMEN_CHECK_TRUE( Client.Values[0ULL] == Axis( 0.0F, 0.0F ) );

    Fixture.Press( EKeys::Right );
    LUMEN_CHECK_EQ( Client.Values.size(), 2ULL );
    LUMEN_CHECK_TRUE( Client.Values.back() == Axis( 1.0F, 0.0F ) );

    Fixture.Press( EKeys::D );
    LUMEN_CHECK_EQ( Client.Values.size(), 2ULL );

    Fixture.Press( EKeys::Down );
    LUMEN_CHECK_EQ( Client.Values.size(), 3ULL );
    LUMEN_CHECK_TRUE( Client.Values.back() == Axis( 1.0F, -1.0F ) );

    Fixture.Press( EKeys::Right, true );
    LUMEN_CHECK_EQ( Client.Values.size(), 3ULL );

    Fixture.Press( EKeys::Left );
    LUMEN_CHECK_EQ( Client.Values.size(), 4ULL );
    LUMEN_CHECK_TRUE( Client.Values.back() == Axis( 0.0F, -1.0F ) );

    /**
     * INFO: Releasing Right alone changes nothing while D (same direction) stays held.
     */
    Fixture.Release( EKeys::Right );
    LUMEN_CHECK_TRUE( Client.Values.back() == Axis( 0.0F, -1.0F ) );

    Fixture.Release( EKeys::D );
    LUMEN_CHECK_TRUE( Client.Values.back() == Axis( -1.0F, -1.0F ) );

    Fixture.Release( EKeys::D );
    Fixture.Release( EKeys::Left );
    Fixture.Release( EKeys::Down );
    LUMEN_CHECK_TRUE( Client.Values.back() == Axis( 0.0F, 0.0F ) );
}

LUMEN_TEST( FInputActions_Button, FiresOnPressEdgeOnly )
{
    FInputFixture Fixture;
    FButtonClientModule Client{ Fixture.Bus, "Player", ResetAction };
    LUMEN_CHECK_HAS_VALUE( Client.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Client.SubscribeResult );
    LUMEN_CHECK_EQ( Client.PressCount, 0U );

    Fixture.Press( EKeys::R );
    LUMEN_CHECK_EQ( Client.PressCount, 1U );

    Fixture.Press( EKeys::R, true );
    LUMEN_CHECK_EQ( Client.PressCount, 1U );

    Fixture.Release( EKeys::R );
    Fixture.Press( EKeys::R );
    LUMEN_CHECK_EQ( Client.PressCount, 2U );
}

LUMEN_TEST( FInputActions_Collision, SameNameDifferentBindingsFailsNamingBothModules )
{
    FInputFixture Fixture;
    FAxisClientModule Alpha{ Fixture.Bus, "Alpha", SpinAction };
    FAxisClientModule Beta{ Fixture.Bus, "Beta", SpinActionNarrowRight };
    LUMEN_CHECK_HAS_VALUE( Alpha.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Alpha.SubscribeResult );
    LUMEN_CHECK_HAS_VALUE( Beta.OnStart() );

    LUMEN_CHECK_HAS_ERROR( Beta.SubscribeResult );
    LUMEN_CHECK_EQ( Beta.SubscribeResult.Error().Code, Runtime::ERuntimeErrorCode::WiringError );
    LUMEN_CHECK_TRUE( Beta.SubscribeResult.Error().Message.find( "Alpha" ) != FString::npos );
    LUMEN_CHECK_TRUE( Beta.SubscribeResult.Error().Message.find( "Beta" ) != FString::npos );
    LUMEN_CHECK_TRUE( Beta.SubscribeResult.Error().Message.find( "Tests.Spin" ) != FString::npos );

    /**
     * INFO: The failed registration left Alpha fully functional.
     */
    Fixture.Press( EKeys::D );
    LUMEN_CHECK_TRUE( Alpha.Values.back() == Axis( 1.0F, 0.0F ) );
}

LUMEN_TEST( FInputActions_Sharing, SameNameSameBindingsSharesOneAction )
{
    FInputFixture Fixture;
    FAxisClientModule First{ Fixture.Bus, "First", SpinAction };
    FAxisClientModule Second{ Fixture.Bus, "Second", SpinAction };
    LUMEN_CHECK_HAS_VALUE( First.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Second.OnStart() );
    LUMEN_CHECK_HAS_VALUE( First.SubscribeResult );
    LUMEN_CHECK_HAS_VALUE( Second.SubscribeResult );

    Fixture.Press( EKeys::A );
    LUMEN_CHECK_TRUE( First.Values.back() == Axis( -1.0F, 0.0F ) );
    LUMEN_CHECK_TRUE( Second.Values.back() == Axis( -1.0F, 0.0F ) );
}

LUMEN_TEST( FInputActions_Override, ConfigurationBindingsReplaceDescriptorBindings )
{
    /**
     * INFO: With an override for the name, every registrant resolves the override bindings:
     *       the descriptor keys go inert and the override keys drive the axis.
     */

    FInputFixture Fixture;
    Fixture.Config.InputConfig.AxisOverrides.push_back( Runtime::FInputAxisBindingOverride{
        .Name  = "Tests.Spin",
        .Left  = { EKeys::Q },
        .Right = { EKeys::E },
        .Up    = { EKeys::T },
        .Down  = { EKeys::G },
    } );

    FAxisClientModule Client{ Fixture.Bus, "Player", SpinActionNarrowRight };
    LUMEN_CHECK_HAS_VALUE( Client.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Client.SubscribeResult );

    const USize AfterSubscribe = Client.Values.size();
    Fixture.Press( EKeys::Right );
    LUMEN_CHECK_EQ( Client.Values.size(), AfterSubscribe );

    Fixture.Press( EKeys::Q );
    LUMEN_CHECK_TRUE( Client.Values.back() == Axis( -1.0F, 0.0F ) );
}

LUMEN_TEST( FInputActions_Lifetime, StopUnregistersAndLaterSubscriberStartsFromNeutral )
{
    FInputFixture Fixture;
    FAxisClientModule First{ Fixture.Bus, "First", SpinAction };
    LUMEN_CHECK_HAS_VALUE( First.OnStart() );
    LUMEN_CHECK_HAS_VALUE( First.SubscribeResult );

    Fixture.Press( EKeys::Right );
    LUMEN_CHECK_TRUE( First.Values.back() == Axis( 1.0F, 0.0F ) );
    const USize CountAtStop = First.Values.size();

    First.OnStop();
    Fixture.Press( EKeys::Left );
    LUMEN_CHECK_EQ( First.Values.size(), CountAtStop );

    /**
     * INFO: The last owner leaving destroys the entry: a later subscriber re-registers the
     *       action and its first delivered value is the neutral replay again.
     */
    FAxisClientModule Second{ Fixture.Bus, "Second", SpinAction };
    LUMEN_CHECK_HAS_VALUE( Second.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Second.SubscribeResult );
    LUMEN_CHECK_EQ( Second.Values.size(), 1ULL );
    LUMEN_CHECK_TRUE( Second.Values[0ULL] == Axis( 0.0F, 0.0F ) );

    /**
     * INFO: Held-key state is provider-global and survives entry recreation: Right+Left from
     *       before the stop are still down, so the first recomputation after their releases
     *       walks through them before D takes effect alone.
     */
    Fixture.Release( EKeys::Right );
    LUMEN_CHECK_TRUE( Second.Values.back() == Axis( -1.0F, 0.0F ) );
    Fixture.Release( EKeys::Left );
    LUMEN_CHECK_TRUE( Second.Values.back() == Axis( 0.0F, 0.0F ) );

    Fixture.Press( EKeys::D );
    LUMEN_CHECK_TRUE( Second.Values.back() == Axis( 1.0F, 0.0F ) );
}

LUMEN_TEST( FInputActions_Headless, NeutralAxisWithoutAnyRawPublisher )
{
    /**
     * INFO: No Application provider, no raw topics advertised: the populated Input module still
     *       accepts the registration and replays the neutral axis.
     */

    Runtime::FEngineBus Bus;
    Runtime::FEngineConfig Config;
    Runtime::FEngineInputModule Input{ Bus, Config };
    LUMEN_CHECK_HAS_VALUE( Input.OnStart() );

    FAxisClientModule Client{ Bus, "Player", SpinAction };
    LUMEN_CHECK_HAS_VALUE( Client.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Client.SubscribeResult );
    LUMEN_CHECK_EQ( Client.Values.size(), 1ULL );
    LUMEN_CHECK_TRUE( Client.Values[0ULL] == Axis( 0.0F, 0.0F ) );
}

LUMEN_TEST( FInputActions_Focus, SyntheticReleasesZeroTheAxis )
{
    /**
     * INFO: End-to-end provider composition: a held key drives the axis, the focus loss makes
     *       the Application provider synthesize its release, and the Input provider recomputes
     *       the axis back to neutral (plus the FocusChanged transition).
     */

    Runtime::FEngineBus Bus;
    Runtime::FEngineConfig Config;
    Runtime::FEngineInputModule Input{ Bus, Config };
    LUMEN_CHECK_HAS_VALUE( Input.OnStart() );
    Bus.Advertise( Topics::Input::KeyDown, "Test" );
    Bus.Advertise( Topics::Input::KeyUp, "Test" );
    Bus.Advertise( Topics::Input::FocusChanged, "Test" );

    FAxisClientModule Client{ Bus, "Player", SpinAction };
    LUMEN_CHECK_HAS_VALUE( Client.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Client.SubscribeResult );

    Runtime::FEngineApplicationModule Application{ Bus };
    Runtime::FEngineMessageHandler Handler{ Application };
    const TSharedRef<FGenericWindow> Window = MakeShared<FGenericWindow>();

    Handler.OnKeyDown( { .Key = EKeys::Right } );
    LUMEN_CHECK_TRUE( Client.Values.back() == Axis( 1.0F, 0.0F ) );

    Handler.OnWindowFocusChanged( Window, false );
    LUMEN_CHECK_TRUE( Client.Values.back() == Axis( 0.0F, 0.0F ) );
}

LUMEN_TEST( FInputCapture_Exclusivity, SecondModuleFailsNamingTheHolder )
{
    FInputFixture Fixture;
    FCaptureClientModule Console{ Fixture.Bus, "Console" };
    FCaptureClientModule Editor{ Fixture.Bus, "Editor" };
    LUMEN_CHECK_HAS_VALUE( Console.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Editor.OnStart() );

    FCaptureRecorder Recorder;
    FSubscription Subscription =
        Fixture.Bus.Subscribe<&FCaptureRecorder::OnCaptureChanged>( Topics::Input::CaptureChanged, &Recorder, "Test" );
    LUMEN_CHECK_EQ( Recorder.States.size(), 1ULL );
    LUMEN_CHECK_FALSE( Recorder.States.back().bCaptured );

    LUMEN_CHECK_HAS_VALUE( Console.CaptureInput() );
    LUMEN_CHECK_HAS_VALUE( Console.CaptureInput() );
    LUMEN_CHECK_EQ( Recorder.States.size(), 2ULL );
    LUMEN_CHECK_TRUE( Recorder.States.back().bCaptured );
    LUMEN_CHECK_TRUE( Recorder.States.back().Owner == "Console" );

    const Runtime::TRuntimeResult<void> Refused = Editor.CaptureInput();
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_EQ( Refused.Error().Code, Runtime::ERuntimeErrorCode::InvalidState );
    LUMEN_CHECK_TRUE( Refused.Error().Message.find( "Console" ) != FString::npos );
    LUMEN_CHECK_TRUE( Refused.Error().Message.find( "Editor" ) != FString::npos );

    /**
     * INFO: A module holding nothing releases nothing, even through the raw command.
     */
    Editor.ReleaseInputCapture();
    Fixture.Bus.Send( Topics::Input::ReleaseCapture, FServiceOwnerRelease{ .Owner = "Editor" } );
    LUMEN_CHECK_TRUE( Recorder.States.back().bCaptured );

    Console.ReleaseInputCapture();
    LUMEN_CHECK_FALSE( Recorder.States.back().bCaptured );
    LUMEN_CHECK_TRUE( Recorder.States.back().Owner.empty() );
    LUMEN_CHECK_HAS_VALUE( Editor.CaptureInput() );
}

LUMEN_TEST( FInputCapture_Actions, NeutralWhileCapturedAndNoPhantomEdgeAfterRelease )
{
    FInputFixture Fixture;
    FAxisClientModule Axes{ Fixture.Bus, "Player", SpinAction };
    FButtonClientModule Button{ Fixture.Bus, "Player.Reset", ResetAction };
    FCaptureClientModule Console{ Fixture.Bus, "Console" };
    LUMEN_CHECK_HAS_VALUE( Axes.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Button.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Console.OnStart() );

    Fixture.Press( EKeys::Right );
    LUMEN_CHECK_TRUE( Axes.Values.back() == Axis( 1.0F, 0.0F ) );
    LUMEN_CHECK_HAS_VALUE( Console.CaptureInput() );
    LUMEN_CHECK_TRUE( Axes.Values.back() == Axis( 0.0F, 0.0F ) );

    const USize ValuesWhileCaptured = Axes.Values.size();
    Fixture.Press( EKeys::Down );
    Fixture.Press( EKeys::R );
    LUMEN_CHECK_EQ( Axes.Values.size(), ValuesWhileCaptured );
    LUMEN_CHECK_EQ( Button.PressCount, 0U );

    /**
     * INFO: Keys still down at release (one held since before capture, two pressed during it)
     *       stay inert, repeats included, until each is physically released.
     */
    Console.ReleaseInputCapture();
    Fixture.Press( EKeys::R, true );
    Fixture.Press( EKeys::R );
    LUMEN_CHECK_EQ( Axes.Values.size(), ValuesWhileCaptured );
    LUMEN_CHECK_EQ( Button.PressCount, 0U );

    Fixture.Release( EKeys::R );
    Fixture.Press( EKeys::R );
    LUMEN_CHECK_EQ( Button.PressCount, 1U );

    Fixture.Release( EKeys::Right );
    Fixture.Release( EKeys::Down );
    LUMEN_CHECK_EQ( Axes.Values.size(), ValuesWhileCaptured );
    Fixture.Press( EKeys::Right );
    LUMEN_CHECK_TRUE( Axes.Values.back() == Axis( 1.0F, 0.0F ) );
}

LUMEN_TEST( FInputCapture_Lifetime, HolderStopReleasesCapture )
{
    FInputFixture Fixture;
    FCaptureClientModule Console{ Fixture.Bus, "Console" };
    FCaptureClientModule Editor{ Fixture.Bus, "Editor" };
    LUMEN_CHECK_HAS_VALUE( Console.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Editor.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Console.CaptureInput() );

    Console.OnStop();
    LUMEN_CHECK_HAS_VALUE( Editor.CaptureInput() );
    LUMEN_CHECK_HAS_ERROR( Console.CaptureInput() );
}

LUMEN_TEST( FInputActions_Script, AButtonTopicIsListedAsLongAsSomeoneOwnsIt )
{
    if constexpr ( not Runtime::bWithScriptBridge )
    {
        return;
    }
    FInputFixture Fixture;
    LUMEN_CHECK_TRUE( Fixture.Bus.FindScriptTopic( ResetAction.Name ) == nullptr );

    FButtonClientModule First{ Fixture.Bus, "First", ResetAction };
    FButtonClientModule Second{ Fixture.Bus, "Second", ResetAction };
    LUMEN_CHECK_HAS_VALUE( First.OnStart() );
    LUMEN_CHECK_HAS_VALUE( Second.OnStart() );
    LUMEN_CHECK_TRUE( Fixture.Bus.FindScriptTopic( ResetAction.Name ) != nullptr );

    First.OnStop();
    LUMEN_CHECK_TRUE( Fixture.Bus.FindScriptTopic( ResetAction.Name ) != nullptr );
    Second.OnStop();
    LUMEN_CHECK_TRUE( Fixture.Bus.FindScriptTopic( ResetAction.Name ) == nullptr );
}

} // namespace Lumen

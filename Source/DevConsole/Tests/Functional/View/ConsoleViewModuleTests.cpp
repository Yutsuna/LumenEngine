/**
 * @file ConsoleViewModuleTests.cpp
 * @brief The console view between a keyboard, a console and an overlay played by the test.
 */

#include <View/ConsoleViewModule.hpp>

#include <Parser/ParserPath.hpp>

#include <Services/WindowService.hpp>

#include <Tests/UnitTest.hpp>

#include <UI/ColorTheme.hpp>
#include <UI/FontAtlas.hpp>
#include <UI/OverlayService.hpp>

namespace Lumen
{

namespace
{

    /** @brief The rest of the engine as the view sees it: window, keyboard, console provider and overlay. */
    class FEngineProbe final : public Runtime::FEngineModule
    {
    public:

        explicit FEngineProbe ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Probe" )
        {
            /* */
        }

        Bool bRefuseCapture = false;
        Bool bRefuseFont    = false;
        TVector<FString> Candidates;
        TVector<FString> HistoryLines;

        Bool bCaptured        = false;
        Bool bVisible         = false;
        Float32 ContentScale  = 1.0F;
        UInt64 FontGeneration = 0ULL;
        UInt32 FontRequests   = 0U;
        UInt32 Submissions    = 0U;
        UInt32 Clears         = 0U;
        TVector<FString> Executed;
        TVector<FString> Completed;
        TOptional<UI::FOverlayLayer> Layer;

        void Press ( const EKeys::Type InKey, const EModifierKey InModifiers = EModifierKey::None ) noexcept
        {
            Publish( Topics::Input::KeyDown,
                     FInputKeyDown{ .Key = InKey, .PhysicalKey = InKey, .Modifiers = InModifiers, .bIsRepeated = false } );
        }

        /** @brief The key above Tab on an AZERTY keyboard: it types `²` once the text is captured. */
        void PressToggle () noexcept
        {
            PublishToggleKey( false );
            PublishToggleText();
        }

        /** @brief What the platform sends while that key is held. */
        void RepeatToggle () noexcept
        {
            PublishToggleKey( true );
            PublishToggleText();
        }

        /** @brief The same, with a layout where the key types nothing. */
        void HoldToggle () noexcept
        {
            PublishToggleKey( true );
        }

        void Print ( const FStringView InText ) noexcept
        {
            Publish( Topics::Console::Output, FConsoleOutputLine{ .Kind = EConsoleLineKind::Log, .Text = FString( InText ) } );
        }

        void Type ( const FStringView InText ) noexcept
        {
            for ( const AnsiChar Character : InText )
            {
                Publish( Topics::Input::Text, FInputText{ .CodePoint = static_cast<UInt32>( Character ) } );
            }
        }

        void Tick ( const Float64 InDeltaSeconds = 1.0 / 60.0 ) noexcept
        {
            Publish( Topics::Frame::Update, Runtime::FBusFrameTick{ .DeltaSeconds = InDeltaSeconds, .Alpha = 0.0 } );
        }

        void Toggle () noexcept
        {
            Send( Topics::Console::Toggle, FConsoleToggle{} );
        }

        void ChangeTheme ( const EConsoleTheme InTheme ) noexcept
        {
            Publish( Topics::Console::ThemeChanged, FConsoleThemeChanged{ .Theme = InTheme } );
        }

        void SetContentScale ( const Float32 InScale ) noexcept
        {
            ContentScale = InScale;
            Publish( Topics::Window::Metrics, FGenericWindowMetrics{ .LogicalSize  = { 800, 600 },
                                                                     .DrawableSize = { static_cast<Int32>( 800.0F * InScale ),
                                                                                       static_cast<Int32>( 600.0F * InScale ) },
                                                                     .ContentScale = InScale } );
        }

        /** @brief What executing the current input line would send, without keeping it. */
        [[nodiscard]] FString Submit ()
        {
            Press( EKeys::Enter );
            return Executed.empty() ? FString{} : Executed.back();
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Advertise( Topics::Input::KeyDown );
            Advertise( Topics::Input::Text );
            Advertise( Topics::Frame::Update );
            Advertise( Topics::Console::Output );
            Advertise( Topics::Console::ThemeChanged );
            Publish( Topics::Window::Metrics,
                     FGenericWindowMetrics{ .LogicalSize = { 800, 600 }, .DrawableSize = { 800, 600 } } );

            Respond( Topics::Input::Capture, this, &FEngineProbe::OnCapture );
            Subscribe( Topics::Input::ReleaseCapture, this, &FEngineProbe::OnReleaseCapture );
            Respond( Topics::Console::Execute, this, &FEngineProbe::OnExecute );
            Respond( Topics::Console::Complete, this, &FEngineProbe::OnComplete );
            Respond( Topics::Console::History, this, &FEngineProbe::OnHistory );
            Subscribe( Topics::Console::Clear, this, &FEngineProbe::OnClear );
            Respond( Topics::Overlay::AcquireFont, this, &FEngineProbe::OnAcquireFont );
            Subscribe( Topics::Overlay::SubmitLayer, this, &FEngineProbe::OnSubmitLayer );
            Subscribe( Topics::Overlay::RemoveLayer, this, &FEngineProbe::OnRemoveLayer );
            Subscribe( Topics::Console::VisibilityChanged, this, &FEngineProbe::OnVisibility, Runtime::EBusTopicNeed::Optional );
            return {};
        }

    private:

        void PublishToggleKey ( const Bool bInRepeated ) noexcept
        {
            Publish( Topics::Input::KeyDown, FInputKeyDown{ .Key         = EKeys::Unknown,
                                                            .PhysicalKey = EKeys::GraveAccent,
                                                            .Modifiers   = EModifierKey::None,
                                                            .bIsRepeated = bInRepeated } );
        }

        void PublishToggleText () noexcept
        {
            if ( bCaptured )
            {
                Publish( Topics::Input::Text, FInputText{ .CodePoint = 0xB2U } );
            }
        }

        [[nodiscard]] Runtime::TRuntimeResult<void> OnCapture ( const Runtime::FBusRequestContext &,
                                                                const FInputCaptureRequest & ) noexcept
        {
            if ( bRefuseCapture )
            {
                return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Update, Runtime::ERuntimeErrorCode::WiringError,
                                                "Input is captured by 'Menu'." );
            }
            bCaptured = true;
            return {};
        }

        void OnReleaseCapture ( const FServiceOwnerRelease & ) noexcept
        {
            bCaptured = false;
        }

        [[nodiscard]] Script::TScriptResult<FString> OnExecute ( const Runtime::FBusRequestContext &,
                                                                 const FString &InLine ) noexcept
        {
            Executed.push_back( InLine );
            return FString{};
        }

        [[nodiscard]] TVector<FString> OnComplete ( const Runtime::FBusRequestContext &, const FString &InLine ) noexcept
        {
            Completed.push_back( InLine );
            return Candidates;
        }

        [[nodiscard]] TVector<FString> OnHistory ( const Runtime::FBusRequestContext &, const FConsoleHistoryQuery & ) noexcept
        {
            return HistoryLines;
        }

        void OnClear ( const FConsoleClear & ) noexcept
        {
            ++Clears;
        }

        [[nodiscard]] UI::FOverlayFontResult OnAcquireFont ( const Runtime::FBusRequestContext &,
                                                             const UI::FOverlayFontRequest & ) noexcept
        {
            ++FontRequests;
            if ( bRefuseFont )
            {
                return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Update, Runtime::ERuntimeErrorCode::WiringError,
                                                "The font is missing." );
            }
            const auto PixelHeight = UI::ResolveOverlayFontPixelHeight( 16U, ContentScale );
            if ( not PixelHeight )
            {
                return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Update, Runtime::ERuntimeErrorCode::WiringError,
                                                std::move( PixelHeight.Error().Message ) );
            }
            auto Baked =
                UI::FFontAtlas::Bake( { .FontPath = "Lumen/Fonts/JetBrainsMono-Regular.ttf", .PixelHeight = *PixelHeight } );
            if ( not Baked )
            {
                return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Update, Runtime::ERuntimeErrorCode::WiringError,
                                                std::move( Baked.Error().Message ) );
            }
            ++FontGeneration;
            return UI::MakeOverlayFont( MakeShared<const UI::FFontAtlas>( std::move( *Baked ) ), ContentScale, FontGeneration );
        }

        void OnSubmitLayer ( const UI::FOverlayLayer &InLayer ) noexcept
        {
            ++Submissions;
            Layer.Emplace( InLayer );
        }

        void OnRemoveLayer ( const UI::FOverlayLayerRemoval & ) noexcept
        {
            Layer.Reset();
        }

        void OnVisibility ( const FConsoleVisibility &InVisibility ) noexcept
        {
            bVisible = InVisibility.bVisible;
        }
    };

    /** @brief The probe and the view, started in the order the engine starts them. */
    struct FViewFixture
    {
        explicit FViewFixture ( const Bool bInEnabled = true, const FStringView InTheme = {} )
        {
            Config.PluginConfigs = Parser::FParserValue::MakeObject();
            LUMEN_CHECK_HAS_VALUE(
                Parser::AssignPath( Config.PluginConfigs, "DevConsole.bEnabled", Parser::FParserValue::MakeBool( bInEnabled ) ) );
            if ( not InTheme.empty() )
            {
                LUMEN_CHECK_HAS_VALUE( Parser::AssignPath( Config.PluginConfigs, "DevConsole.Theme",
                                                           Parser::FParserValue::MakeString( FString( InTheme ) ) ) );
            }
            View = MakeUnique<DevConsole::FConsoleViewModule>( Bus, Config );
            LUMEN_CHECK_HAS_VALUE( Engine.OnStart() );
            LUMEN_CHECK_HAS_VALUE( View->OnStart() );
        }

        ~FViewFixture ()
        {
            View->OnStop();
            Engine.OnStop();
        }

        /** @brief Opens the console with its key and lets the curtain fall. */
        void Open ()
        {
            Engine.PressToggle();
            LUMEN_CHECK_TRUE( Engine.bCaptured );
            Engine.Tick( 1.0 );
        }

        Runtime::FEngineBus Bus;
        Runtime::FEngineConfig Config;
        FEngineProbe Engine{ Bus };
        TUniquePtr<DevConsole::FConsoleViewModule> View;
    };

} // namespace

LUMEN_TEST( FConsoleViewModule_Toggle, TakesTheKeyboardShowsALayerAndGivesBothBack )
{
    FViewFixture Fixture;
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 0U );

    Fixture.Open();
    LUMEN_CHECK_TRUE( Fixture.Engine.bVisible );
    LUMEN_CHECK_TRUE( Fixture.Engine.Layer.HasValue() );
    LUMEN_CHECK_EQ( Fixture.Engine.Layer->Name, "Console" );
    LUMEN_CHECK_FALSE( Fixture.Engine.Layer->Frame.IsEmpty() );

    Fixture.Engine.PressToggle();
    LUMEN_CHECK_FALSE( Fixture.Engine.bCaptured );
    LUMEN_CHECK_FALSE( Fixture.Engine.bVisible );
    LUMEN_CHECK_TRUE( Fixture.Engine.Layer.HasValue() );
    Fixture.Engine.Tick( 1.0 );
    LUMEN_CHECK_FALSE( Fixture.Engine.Layer.HasValue() );

    Fixture.Engine.Toggle();
    LUMEN_CHECK_TRUE( Fixture.Engine.bCaptured );
    Fixture.Engine.Press( EKeys::Escape );
    LUMEN_CHECK_FALSE( Fixture.Engine.bCaptured );
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 1U );
}

LUMEN_TEST( FConsoleViewModule_Metrics, ContentScaleRebuildsTheOpenPainterAndStaysLazyWhenClosed )
{
    FViewFixture Fixture;
    Fixture.Engine.SetContentScale( 2.0F );
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 0U );

    Fixture.Open();
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 1U );
    const UInt64 FirstGeneration = Fixture.Engine.Layer->FontGeneration;

    Fixture.Engine.SetContentScale( 1.5F );
    Fixture.Engine.Tick();
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 2U );
    LUMEN_CHECK_TRUE( Fixture.Engine.Layer->FontGeneration != FirstGeneration );
    LUMEN_CHECK_FALSE( Fixture.Engine.Layer->Frame.IsEmpty() );

    Fixture.Engine.SetContentScale( 1.5F );
    Fixture.Engine.Tick();
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 2U );
}

LUMEN_TEST( FConsoleViewModule_Toggle, TheKeyTypesNothingAndDoesNotFlickerWhileHeld )
{
    FViewFixture Fixture;
    Fixture.Open();
    Fixture.Engine.RepeatToggle();
    LUMEN_CHECK_TRUE( Fixture.Engine.bCaptured );
    Fixture.Engine.Tick();
    Fixture.Engine.Tick();
    Fixture.Engine.Type( "help" );
    LUMEN_CHECK_EQ( Fixture.Engine.Submit(), "help" );
}

LUMEN_TEST( FConsoleViewModule_Toggle, AKeyThatTypesNothingDoesNotEatTheNextCharacter )
{
    FViewFixture Fixture;
    Fixture.Engine.Toggle();
    Fixture.Engine.Type( "a" );
    LUMEN_CHECK_EQ( Fixture.Engine.Submit(), "a" );

    Fixture.Engine.HoldToggle();
    Fixture.Engine.Tick();
    Fixture.Engine.Tick();
    Fixture.Engine.Type( "b" );
    LUMEN_CHECK_EQ( Fixture.Engine.Submit(), "b" );
}

LUMEN_TEST( FConsoleViewModule_Toggle, StaysClosedWithoutTheKeyboardOrTheFont )
{
    FViewFixture Fixture;
    Fixture.Engine.bRefuseCapture = true;
    Fixture.Engine.Toggle();
    Fixture.Engine.Tick( 1.0 );
    LUMEN_CHECK_FALSE( Fixture.Engine.bVisible );
    LUMEN_CHECK_FALSE( Fixture.Engine.Layer.HasValue() );

    FViewFixture Fontless;
    Fontless.Engine.bRefuseFont = true;
    Fontless.Engine.Toggle();
    Fontless.Engine.Toggle();
    LUMEN_CHECK_FALSE( Fontless.Engine.bCaptured );
    LUMEN_CHECK_EQ( Fontless.Engine.FontRequests, 1U );
}

LUMEN_TEST( FConsoleViewModule_Toggle, ADisabledConsoleIgnoresItsKey )
{
    FViewFixture Fixture( false );
    Fixture.Engine.PressToggle();
    LUMEN_CHECK_FALSE( Fixture.Engine.bCaptured );
}

LUMEN_TEST( FConsoleViewModule_Toggle, StoppingWhileOpenLeavesNothingBehind )
{
    FViewFixture Fixture;
    Fixture.Open();
    Fixture.View->OnStop();
    LUMEN_CHECK_FALSE( Fixture.Engine.bCaptured );
    LUMEN_CHECK_FALSE( Fixture.Engine.Layer.HasValue() );
}

LUMEN_TEST( FConsoleViewModule_Input, EnterExecutesShiftEnterAddsALineAndBlankIsIgnored )
{
    FViewFixture Fixture;
    Fixture.Open();
    Fixture.Engine.Type( "get A" );
    Fixture.Engine.Press( EKeys::Enter, EModifierKey::Shift );
    Fixture.Engine.Type( "get B" );
    LUMEN_CHECK_TRUE( Fixture.Engine.Executed.empty() );
    LUMEN_CHECK_EQ( Fixture.Engine.Submit(), "get A\nget B" );

    Fixture.Engine.Type( "  " );
    Fixture.Engine.Press( EKeys::Enter );
    LUMEN_CHECK_EQ( Fixture.Engine.Executed.size(), 1ULL );
}

LUMEN_TEST( FConsoleViewModule_Input, ShortcutsNeedControlAlone )
{
    FViewFixture Fixture;
    Fixture.Open();
    Fixture.Engine.Type( "one two" );
    Fixture.Engine.Press( EKeys::Left, EModifierKey::Control );
    Fixture.Engine.Type( "x" );
    Fixture.Engine.Press( EKeys::C, EModifierKey::Control | EModifierKey::Alt );
    LUMEN_CHECK_EQ( Fixture.Engine.Submit(), "one xtwo" );

    Fixture.Engine.Type( "dropped" );
    Fixture.Engine.Press( EKeys::C, EModifierKey::Control );
    Fixture.Engine.Type( "kept" );
    LUMEN_CHECK_EQ( Fixture.Engine.Submit(), "kept" );

    Fixture.Engine.Press( EKeys::L, EModifierKey::Control );
    LUMEN_CHECK_EQ( Fixture.Engine.Clears, 1U );
}

LUMEN_TEST( FConsoleViewModule_Input, TabCompletesAsFarAsItCanThenListsTheCandidates )
{
    FViewFixture Fixture;
    Fixture.Open();
    Fixture.Engine.Candidates = { "Renderer.Technique", "Renderer.TargetSamples" };
    Fixture.Engine.Type( "rend" );
    Fixture.Engine.Press( EKeys::Tab );
    Fixture.Engine.Tick();
    const USize Plain = Fixture.Engine.Layer->Frame.Vertices.size();
    LUMEN_CHECK_EQ( Fixture.Engine.Completed.back(), "rend" );

    Fixture.Engine.Press( EKeys::Tab );
    Fixture.Engine.Tick();
    LUMEN_CHECK_EQ( Fixture.Engine.Completed.back(), "Renderer.T" );
    LUMEN_CHECK_TRUE( Fixture.Engine.Layer->Frame.Vertices.size() > Plain );
    LUMEN_CHECK_EQ( Fixture.Engine.Submit(), "Renderer.T" );
}

/* */

LUMEN_TEST( FConsoleViewModule_Input, TabCyclesTheListedCandidatesAndShiftTabGoesBack )
{
    FViewFixture Fixture;
    Fixture.Open();
    Fixture.Engine.Candidates = { "Renderer.Technique", "Renderer.TargetSamples" };
    Fixture.Engine.Type( "rend" );
    Fixture.Engine.Press( EKeys::Tab );
    Fixture.Engine.Press( EKeys::Tab );
    Fixture.Engine.Press( EKeys::Tab );
    Fixture.Engine.Press( EKeys::Tab );
    Fixture.Engine.Press( EKeys::Tab );
    LUMEN_CHECK_EQ( Fixture.Engine.Submit(), "Renderer.Technique" );

    FViewFixture Back;
    Back.Open();
    Back.Engine.Candidates = { "Renderer.Technique", "Renderer.TargetSamples" };
    Back.Engine.Type( "rend" );
    Back.Engine.Press( EKeys::Tab );
    Back.Engine.Press( EKeys::Tab );
    Back.Engine.Press( EKeys::Tab );
    Back.Engine.Press( EKeys::LeftShift );
    Back.Engine.Press( EKeys::Tab, EModifierKey::Shift );
    LUMEN_CHECK_EQ( Back.Engine.Submit(), "Renderer.TargetSamples" );
}

/* */

LUMEN_TEST( FConsoleViewModule_Input, TypingAfterTheListCompletesFromTheNewText )
{
    FViewFixture Fixture;
    Fixture.Open();
    Fixture.Engine.Candidates = { "Renderer.Technique", "Renderer.TargetSamples" };
    Fixture.Engine.Type( "rend" );
    Fixture.Engine.Press( EKeys::Tab );
    Fixture.Engine.Press( EKeys::Tab );
    Fixture.Engine.Type( "x" );
    Fixture.Engine.Press( EKeys::Tab );
    LUMEN_CHECK_EQ( Fixture.Engine.Completed.back(), "Renderer.Tx" );
}

LUMEN_TEST( FConsoleViewModule_Input, ArrowsWalkTheHistoryOnceOutOfLines )
{
    FViewFixture Fixture;
    Fixture.Open();
    Fixture.Engine.HistoryLines = { "older", "two\nlines" };
    Fixture.Engine.Type( "draft" );
    Fixture.Engine.Press( EKeys::Up );
    Fixture.Engine.Press( EKeys::Up );
    Fixture.Engine.Press( EKeys::Up );
    LUMEN_CHECK_EQ( Fixture.Engine.Submit(), "older" );

    Fixture.Engine.Type( "draft" );
    Fixture.Engine.Press( EKeys::Up );
    Fixture.Engine.Press( EKeys::Down );
    LUMEN_CHECK_EQ( Fixture.Engine.Submit(), "draft" );
}

LUMEN_TEST( FConsoleViewModule_Theme, DrawsWithTheConfiguredFlavorAndDefaultsToLatte )
{
    FViewFixture Mocha( true, "Mocha" );
    Mocha.Open();
    const Maths::FColor MochaCurtain = Mocha.Engine.Layer->Frame.Vertices[0].Color;
    LUMEN_CHECK_TRUE( MochaCurtain == UI::Themes::CatppuccinMocha.Background.WithAlpha( 0.94F ).Premultiplied() );

    FViewFixture Latte;
    Latte.Open();
    const Maths::FColor LatteCurtain = Latte.Engine.Layer->Frame.Vertices[0].Color;
    LUMEN_CHECK_TRUE( LatteCurtain == UI::Themes::CatppuccinLatte.Background.WithAlpha( 0.94F ).Premultiplied() );
    LUMEN_CHECK_TRUE( LatteCurtain != MochaCurtain );
}

LUMEN_TEST( FConsoleViewModule_Theme, RuntimeChangeRepaintsTheOpenConsoleWithoutRebuildingTheFont )
{
    FViewFixture Fixture( true, "Latte" );
    Fixture.Open();
    const Maths::FColor LatteCurtain = Fixture.Engine.Layer->Frame.Vertices[0].Color;
    LUMEN_CHECK_TRUE( LatteCurtain == UI::Themes::CatppuccinLatte.Background.WithAlpha( 0.94F ).Premultiplied() );
    const UInt32 Settled = Fixture.Engine.Submissions;

    Fixture.Engine.ChangeTheme( EConsoleTheme::Mocha );
    Fixture.Engine.Tick( 0.001 );
    const Maths::FColor MochaCurtain = Fixture.Engine.Layer->Frame.Vertices[0].Color;
    LUMEN_CHECK_TRUE( MochaCurtain == UI::Themes::CatppuccinMocha.Background.WithAlpha( 0.94F ).Premultiplied() );
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 1U );
    LUMEN_CHECK_EQ( Fixture.Engine.Submissions, Settled + 1U );
}

/* */

LUMEN_TEST( FConsoleViewModule_Theme, AChangeWhileClosedIsUsedAtTheNextOpening )
{
    FViewFixture Fixture( true, "Latte" );
    Fixture.Engine.ChangeTheme( EConsoleTheme::Macchiato );
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 0U );

    Fixture.Open();
    const Maths::FColor Curtain = Fixture.Engine.Layer->Frame.Vertices[0].Color;
    LUMEN_CHECK_TRUE( Curtain == UI::Themes::CatppuccinMacchiato.Background.WithAlpha( 0.94F ).Premultiplied() );
    LUMEN_CHECK_EQ( Fixture.Engine.FontRequests, 1U );
}

/* */

LUMEN_TEST( FConsoleViewModule_Theme, AnUnknownFlavorIsRejectedAtStart )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineConfig Config;
    Config.PluginConfigs = Parser::FParserValue::MakeObject();
    LUMEN_CHECK_HAS_VALUE(
        Parser::AssignPath( Config.PluginConfigs, "DevConsole.Theme", Parser::FParserValue::MakeString( "Elephant" ) ) );

    FEngineProbe Engine{ Bus };
    LUMEN_CHECK_HAS_VALUE( Engine.OnStart() );
    DevConsole::FConsoleViewModule View( Bus, Config );
    LUMEN_CHECK_HAS_ERROR( View.OnStart() );
    Engine.OnStop();
}

LUMEN_TEST( FConsoleViewModule_Layer, IsSubmittedOnlyWhenSomethingChanges )
{
    FViewFixture Fixture;
    Fixture.Open();
    const UInt32 Settled = Fixture.Engine.Submissions;
    Fixture.Engine.Tick( 0.001 );
    LUMEN_CHECK_EQ( Fixture.Engine.Submissions, Settled );

    Fixture.Engine.Print( "hello" );
    Fixture.Engine.Tick( 0.001 );
    LUMEN_CHECK_EQ( Fixture.Engine.Submissions, Settled + 1U );

    Fixture.Engine.Tick( 0.6 );
    LUMEN_CHECK_EQ( Fixture.Engine.Submissions, Settled + 2U );
}

} // namespace Lumen

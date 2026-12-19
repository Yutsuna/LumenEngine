/**
 * @file ConsoleViewModule.cpp
 * @brief The console view.
 */

#include <View/ConsoleViewModule.hpp>

#include <Algo/Any.hpp>

#include <Console/ConsoleCompletion.hpp>

#include <Logging/Logger.hpp>

#include <Services/WindowService.hpp>

#include <Maths/Scalar.hpp>
#include <String/StringUtils.hpp>

#include <UI/ColorTheme.hpp>
#include <UI/OverlayService.hpp>

LUMEN_LOG_DEFINE_CATEGORY( LogConsoleView, "ConsoleView" );

/**
 * Private
 */

namespace
{

inline constexpr Lumen::FStringView LayerName = "Console";

/** @brief Above the layers a game draws. */
inline constexpr Lumen::Int32 LayerOrder = 1000;

/** @brief The caret shows for this long, then hides for as long. */
inline constexpr Lumen::Float64 BlinkSecondsPerState = 0.5;

/** @brief The rows one notch of the wheel moves. */
inline constexpr Lumen::ISize WheelRows = 3;

/** @brief The text of a key comes right after it: in the same frame, or in the next one. */
inline constexpr Lumen::UInt32 TextDelayFrames = 2U;

/* */

/** @brief Keys that only set the modifiers of the key pressed with them: they edit nothing, so they end no cycle. */
[[nodiscard]] Lumen::Bool IsModifierKey ( const Lumen::EKeys::Type InKey ) noexcept
{
    switch ( InKey )
    {
    case Lumen::EKeys::Shift:
    case Lumen::EKeys::Control:
    case Lumen::EKeys::Alt:
    case Lumen::EKeys::LeftControl:
    case Lumen::EKeys::LeftShift:
    case Lumen::EKeys::LeftAlt:
    case Lumen::EKeys::LeftGui:
    case Lumen::EKeys::RightControl:
    case Lumen::EKeys::RightShift:
    case Lumen::EKeys::RightAlt:
    case Lumen::EKeys::RightGui:
    case Lumen::EKeys::LeftMeta:
    case Lumen::EKeys::RightMeta:
    case Lumen::EKeys::LeftHyper:
    case Lumen::EKeys::RightHyper:
    case Lumen::EKeys::Level5Shift:
        return true;
    default:
        return false;
    }
}

/** @brief The UI theme the flavor names; an out-of-range value keeps the default. */
[[nodiscard]] const Lumen::UI::FColorTheme &ResolveConsoleTheme ( const Lumen::EConsoleTheme InTheme ) noexcept
{
    switch ( InTheme )
    {
    case Lumen::EConsoleTheme::Latte:
        return Lumen::UI::Themes::CatppuccinLatte;
    case Lumen::EConsoleTheme::Frappe:
        return Lumen::UI::Themes::CatppuccinFrappe;
    case Lumen::EConsoleTheme::Macchiato:
        return Lumen::UI::Themes::CatppuccinMacchiato;
    case Lumen::EConsoleTheme::Mocha:
        break;
    }
    return Lumen::UI::Themes::CatppuccinMocha;
}

} // namespace

/**
 * Public
 */

Lumen::DevConsole::FConsoleViewModule::FConsoleViewModule ( Runtime::FEngineBus &InBus,
                                                            const Runtime::FEngineConfig &InConfig ) noexcept
    : FEngineModule( InBus, ConsoleViewName ), Settings( InConfig, LUMEN_MODULE_NAME ), Theme( Settings->Theme ),
      Scrollback( Settings->ScrollbackLines )
{
    /* */
}

/**
 * Private
 */

Lumen::Runtime::TRuntimeResult<void> Lumen::DevConsole::FConsoleViewModule::OnStartImpl () noexcept
{
    LUMEN_TRY( Settings.GetStatus() );
    if ( not Settings->bEnabled )
    {
        return {};
    }

    Advertise( Topics::Console::Toggle );
    Advertise( Topics::Console::VisibilityChanged, FConsoleVisibility{} );
    Subscribe( Topics::Console::Toggle, this, &FConsoleViewModule::OnToggle );

    /**
     * INFO: All Optional: a headless run has neither window nor keyboard, and the view then just never opens.
     */
    constexpr Runtime::EBusTopicNeed Optional = Runtime::EBusTopicNeed::Optional;
    Subscribe( Topics::Console::Output, this, &FConsoleViewModule::OnOutput, Optional );
    Subscribe( Topics::Console::Clear, this, &FConsoleViewModule::OnClear, Optional );
    Subscribe( Topics::Console::PromptChanged, this, &FConsoleViewModule::OnPromptChanged, Optional );
    Subscribe( Topics::Console::ThemeChanged, this, &FConsoleViewModule::OnThemeChanged, Optional );
    Subscribe( Topics::Window::Metrics, this, &FConsoleViewModule::OnWindowMetrics, Optional );
    Subscribe( Topics::Input::KeyDown, this, &FConsoleViewModule::OnKeyDown, Optional );
    Subscribe( Topics::Input::Text, this, &FConsoleViewModule::OnText, Optional );
    Subscribe( Topics::Input::MouseWheel, this, &FConsoleViewModule::OnMouseWheel, Optional );
    Subscribe( Topics::Frame::Update, this, &FConsoleViewModule::OnFrameUpdate, Optional );
    return {};
}

/* */

void Lumen::DevConsole::FConsoleViewModule::OnStopImpl () noexcept
{
    if ( not Curtain.IsHidden() )
    {
        RemoveLayer();
    }
}

/* */

void Lumen::DevConsole::FConsoleViewModule::OnOutput ( const FConsoleOutputLine &InLine ) noexcept
{
    FConsoleOutputLine Line = InLine;
    if ( Line.Kind == EConsoleLineKind::Input )
    {
        Line.Text = Prompt + " " + Line.Text;
    }
    Scrollback.Add( std::move( Line ) );
    bChanged = true;
}

/* */

void Lumen::DevConsole::FConsoleViewModule::OnClear ( const FConsoleClear & /** InClear */ ) noexcept
{
    Scrollback.Clear();
    bChanged = true;
}

/* */

void Lumen::DevConsole::FConsoleViewModule::OnPromptChanged ( const FConsolePrompt &InPrompt ) noexcept
{
    Prompt   = InPrompt.Text;
    bChanged = true;
}

/* */

void Lumen::DevConsole::FConsoleViewModule::OnThemeChanged ( const FConsoleThemeChanged &InTheme ) noexcept
{
    if ( InTheme.Theme == Theme )
    {
        return;
    }
    Theme = InTheme.Theme;
    if ( Painter )
    {
        Painter->SetStyle( MakeConsoleStyle( ResolveConsoleTheme( Theme ) ) );
    }
    bChanged = true;
}

/* */

void Lumen::DevConsole::FConsoleViewModule::OnToggle ( const FConsoleToggle & /** InToggle */ ) noexcept
{
    if ( Curtain.IsOpen() )
    {
        Close();
    }
    else
    {
        Open();
    }
}

/* */

void Lumen::DevConsole::FConsoleViewModule::OnWindowMetrics ( const FGenericWindowMetrics &InMetrics ) noexcept
{
    Extent         = MakeWindowExtent( static_cast<UInt32>( Maths::Max( InMetrics.LogicalSize.X, 0 ) ),
                                       static_cast<UInt32>( Maths::Max( InMetrics.LogicalSize.Y, 0 ) ) );
    ContentScale   = InMetrics.ContentScale;
    bPainterFailed = false;
    if ( Painter and not Curtain.IsHidden() )
    {
        static_cast<void>( EnsurePainter() );
    }
    bChanged = true;
}

/* */

void Lumen::DevConsole::FConsoleViewModule::OnKeyDown ( const FInputKeyDown &InKey ) noexcept
{
    /**
     * NOTE: The physical key: the same one, above Tab, whatever the layout prints on it.
     */

    const Bool bToggles = Algo::AnyOf( Settings->ToggleKeys, [&InKey] ( const EKeys::Type InToggleKey ) noexcept -> Bool
    {
        return InToggleKey == InKey.PhysicalKey;
    } );
    if ( bToggles )
    {
        if ( not InKey.bIsRepeated )
        {
            OnToggle( {} );
        }

        /**
         * NOTE: A key that types something (`²` on AZERTY) must not type it in the console it opens, nor while held.
         */

        SwallowTextFrames = TextDelayFrames;
        return;
    }
    if ( Curtain.IsOpen() )
    {
        HandleKey( InKey );
        MarkEdited();
    }
}

/* */

void Lumen::DevConsole::FConsoleViewModule::OnText ( const FInputText &InText ) noexcept
{
    if ( SwallowTextFrames > 0U )
    {
        SwallowTextFrames = 0U;
        return;
    }
    if ( Curtain.IsOpen() and not IsControlCodePoint( InText.CodePoint ) )
    {
        Editor.Insert( InText.CodePoint );
        Completion.End();
        MarkEdited();
    }
}

/* */

void Lumen::DevConsole::FConsoleViewModule::OnMouseWheel ( const FInputMouseWheel &InWheel ) noexcept
{
    if ( Curtain.IsOpen() )
    {
        Scrollback.Scroll( InWheel.Delta > 0 ? WheelRows : -WheelRows );
        bChanged = true;
    }
}

/* */

void Lumen::DevConsole::FConsoleViewModule::OnFrameUpdate ( const Runtime::FBusFrameTick &InTick ) noexcept
{
    if ( SwallowTextFrames > 0U )
    {
        --SwallowTextFrames;
    }
    if ( Curtain.IsHidden() )
    {
        return;
    }

    if ( Curtain.Advance( InTick.DeltaSeconds ) )
    {
        bChanged = true;
    }
    if ( Curtain.IsHidden() )
    {
        RemoveLayer();
        return;
    }

    BlinkSeconds += InTick.DeltaSeconds;
    if ( BlinkSeconds >= BlinkSecondsPerState )
    {
        BlinkSeconds  = 0.0;
        bCaretVisible = not bCaretVisible;
        bChanged      = true;
    }
    if ( bChanged )
    {
        SubmitLayer();
        bChanged = false;
    }
}

/* */

void Lumen::DevConsole::FConsoleViewModule::Open () noexcept
{
    if ( not EnsurePainter() )
    {
        return;
    }
    if ( const Runtime::TRuntimeResult<void> Captured = CaptureInput(); not Captured )
    {
        LUMEN_LOG_WARNING( LogConsoleView, "The console cannot open: {}", Captured.Error().Message );
        return;
    }

    Curtain.Open();
    MarkEdited();
    Publish( Topics::Console::VisibilityChanged, FConsoleVisibility{ .bVisible = true } );
}

/* */

void Lumen::DevConsole::FConsoleViewModule::Close () noexcept
{
    ReleaseInputCapture();
    Curtain.Close();
    Completion.End();
    Publish( Topics::Console::VisibilityChanged, FConsoleVisibility{ .bVisible = false } );
}

/* */

Lumen::Bool Lumen::DevConsole::FConsoleViewModule::EnsurePainter () noexcept
{
    if ( Painter and PainterScale == ContentScale )
    {
        return true;
    }
    if ( bPainterFailed and not Painter )
    {
        return false;
    }

    TOptional<FConsolePainter> Updated = BuildPainter();
    if ( not Updated )
    {
        LUMEN_LOG_ERROR( LogConsoleView, "The console cannot acquire a font at content scale {}.", ContentScale );
        bPainterFailed = not Painter.HasValue();
        return false;
    }

    Painter.Emplace( std::move( *Updated ) );
    PainterScale = ContentScale;
    return true;
}

/* */

Lumen::TOptional<Lumen::DevConsole::FConsolePainter> Lumen::DevConsole::FConsoleViewModule::BuildPainter () noexcept
{
    Runtime::TRuntimeResult<UI::FOverlayFont> Font = CallService( Topics::Overlay::AcquireFont, UI::FOverlayFontRequest{} );
    if ( not Font )
    {
        LUMEN_LOG_ERROR( LogConsoleView, "The console has no font: {}", Font.Error().Message );
        return {};
    }
    return TOptional<FConsolePainter>( FConsolePainter( std::move( *Font ), MakeConsoleStyle( ResolveConsoleTheme( Theme ) ) ) );
}

/* */

void Lumen::DevConsole::FConsoleViewModule::HandleKey ( const FInputKeyDown &InKey ) noexcept
{
    if ( InKey.Key == EKeys::Tab )
    {
        CompleteInput( ( InKey.Modifiers & EModifierKey::Shift ) == EModifierKey::Shift );
        return;
    }
    if ( IsModifierKey( InKey.Key ) )
    {
        return;
    }
    Completion.End();

    /**
     * NOTE: Control with Alt is AltGr, which types characters: it makes no shortcut.
     */
    if ( ( InKey.Modifiers & ( EModifierKey::Control | EModifierKey::Alt ) ) == EModifierKey::Control )
    {
        HandleShortcut( InKey.Key );
        return;
    }

    switch ( InKey.Key )
    {
    case EKeys::Escape:
        Close();
        break;
    case EKeys::Enter:
    case EKeys::NumPadEnter:
        if ( ( InKey.Modifiers & EModifierKey::Shift ) == EModifierKey::Shift )
        {
            Editor.Insert( static_cast<UInt32>( '\n' ) );
        }
        else
        {
            Submit();
        }
        break;
    case EKeys::Backspace:
        Editor.EraseBackward();
        break;
    case EKeys::Delete:
        Editor.EraseForward();
        break;
    case EKeys::Left:
        Editor.MoveLeft();
        break;
    case EKeys::Right:
        Editor.MoveRight();
        break;
    case EKeys::Home:
        Editor.MoveToLineStart();
        break;
    case EKeys::End:
        Editor.MoveToLineEnd();
        break;
    case EKeys::Up:
        if ( not Editor.MoveUp() )
        {
            BrowseHistory( true );
        }
        break;
    case EKeys::Down:
        if ( not Editor.MoveDown() )
        {
            BrowseHistory( false );
        }
        break;
    case EKeys::PageUp:
        Scrollback.ScrollPages( 1 );
        break;
    case EKeys::PageDown:
        Scrollback.ScrollPages( -1 );
        break;
    default:
        break;
    }
}

/* */

void Lumen::DevConsole::FConsoleViewModule::HandleShortcut ( const EKeys::Type InKey ) noexcept
{
    switch ( InKey )
    {
    case EKeys::Left:
        Editor.MoveWordLeft();
        break;
    case EKeys::Right:
        Editor.MoveWordRight();
        break;
    case EKeys::L:
        Send( Topics::Console::Clear, FConsoleClear{} );
        break;
    case EKeys::C:
        Editor.Clear();
        History.End();
        break;
    default:
        break;
    }
}

/* */

void Lumen::DevConsole::FConsoleViewModule::Submit () noexcept
{
    const FString Line = Editor.GetText();
    Editor.Clear();
    History.End();
    Completion.End();
    Scrollback.ScrollToLatest();
    if ( IsSpace( FStringView( Line ) ) )
    {
        return;
    }

    /**
     * NOTE: What the line answers, errors included, comes back through Console.Output.
     */
    if ( not Request( Topics::Console::Execute, Line ) ) [[unlikely]]
    {
        LUMEN_LOG_WARNING( LogConsoleView, "No console answers '{}'.", Line );
    }
}

/* */

void Lumen::DevConsole::FConsoleViewModule::CompleteInput ( const Bool bInBack ) noexcept
{
    if ( Completion.IsCycling() )
    {
        if ( const TOptional<FString> Candidate = Completion.Step( bInBack ) )
        {
            Editor.ReplaceBeforeCaret( *Candidate );
        }
        return;
    }

    const FString Typed       = Editor.GetTextBeforeCaret();
    TVector<FString> Accepted = Request( Topics::Console::Complete, Typed ).ValueOr( TVector<FString>{} );
    if ( Accepted.empty() )
    {
        return;
    }
    if ( const FString Common = FindCommonPrefix( Accepted ); Common != Typed )
    {
        Editor.ReplaceBeforeCaret( Common );
    }
    else if ( Accepted.size() > 1ULL )
    {
        Completion.Begin( std::move( Accepted ) );
    }
}

/* */

void Lumen::DevConsole::FConsoleViewModule::BrowseHistory ( const Bool bInBack ) noexcept
{
    if ( not History.IsBrowsing() )
    {
        History.Begin( Request( Topics::Console::History, FConsoleHistoryQuery{} ).ValueOr( TVector<FString>{} ),
                       Editor.GetText() );
    }
    if ( const TOptional<FString> Line = bInBack ? History.GoBack() : History.GoForward() )
    {
        Editor.SetText( *Line );
    }
}

/* */

void Lumen::DevConsole::FConsoleViewModule::SubmitLayer () noexcept
{
    const FString Input = Editor.GetText();
    const FConsoleScene Scene{ .Extent          = Extent,
                               .Opening         = Curtain.GetOpening(),
                               .Prompt          = Prompt,
                               .Input           = Input,
                               .CaretOffset     = Editor.GetTextBeforeCaret().size(),
                               .bCaretVisible   = bCaretVisible,
                               .Suggestions     = Completion.GetCandidates(),
                               .SuggestionIndex = Completion.GetSelection() };
    Send( Topics::Overlay::SubmitLayer, UI::FOverlayLayer{ .Name           = FString( LayerName ),
                                                           .Order          = LayerOrder,
                                                           .FontGeneration = Painter->GetFontGeneration(),
                                                           .Frame          = Painter->Paint( Scene, Scrollback ) } );
}

/* */

void Lumen::DevConsole::FConsoleViewModule::RemoveLayer () noexcept
{
    Send( Topics::Overlay::RemoveLayer, UI::FOverlayLayerRemoval{ .Name = FString( LayerName ) } );
}

/* */

void Lumen::DevConsole::FConsoleViewModule::MarkEdited () noexcept
{
    bChanged      = true;
    bCaretVisible = true;
    BlinkSeconds  = 0.0;
}

/**
 * Registration
 */

namespace
{

/**
 * INFO: The second plugin of this module, started after the provider it shows and the overlay it draws in.
 */
const Lumen::Runtime::FEnginePluginRegistrar ConsoleViewRegistrar{
    { .Name         = Lumen::DevConsole::ConsoleViewName,
      .Dependencies = LUMEN_MODULE_NAME "," LUMEN_PLUGIN_DEPENDENCIES,
      .Create       = &Lumen::Runtime::CreateEnginePlugin<Lumen::DevConsole::FConsoleViewModule> } };

} // namespace

/**
 * @file DevConsoleModule.cpp
 * @brief The developer console provider.
 */

#include <DevConsoleModule.hpp>

#include <Console/ConsoleFormat.hpp>

#include <Filesystem/Path.hpp>

#include <Logging/Logger.hpp>

#include <Meta/Reflection.hpp>

#include <String/StringUtils.hpp>
#include <String/TextScanner.hpp>

#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogDevConsole, "DevConsole" );

/**
 * Private
 */

namespace
{

/** @brief Nothing for no value, the value for one, an array for several. */
Lumen::Script::FValue ToConsoleValue ( Lumen::TVector<Lumen::Script::FValue> InValues ) noexcept
{
    if ( InValues.empty() )
    {
        return Lumen::Script::FValue::MakeString( {} );
    }
    if ( InValues.size() == 1ULL )
    {
        return std::move( InValues.front() );
    }

    Lumen::Script::FValue Array = Lumen::Script::FValue::MakeArray();
    Array.Items                 = std::move( InValues );
    return Array;
}

/* */

/** @brief Whether InTheme is one of the Catppuccin flavors the console knows. */
[[nodiscard]] Lumen::Bool IsValidConsoleTheme ( const Lumen::EConsoleTheme InTheme ) noexcept
{
    switch ( InTheme )
    {
    case Lumen::EConsoleTheme::Latte:
    case Lumen::EConsoleTheme::Frappe:
    case Lumen::EConsoleTheme::Macchiato:
    case Lumen::EConsoleTheme::Mocha:
        return true;
    }
    return false;
}

} // namespace

/**
 * Public
 */

Lumen::DevConsole::FDevConsoleModule::FDevConsoleModule ( Runtime::FEngineBus &InBus,
                                                          const Runtime::FEngineConfig &InConfig ) noexcept
    : FDevConsoleModule( InBus, InConfig, Filesystem::GetDefaultFileSystem() )
{
    /* */
}

/* */

Lumen::DevConsole::FDevConsoleModule::FDevConsoleModule ( Runtime::FEngineBus &InBus,
                                                          const Runtime::FEngineConfig &InConfig,
                                                          Filesystem::IFileSystem &InFileSystem ) noexcept
    : FEngineModule( InBus, LUMEN_MODULE_NAME ), FileSystem( InFileSystem ), Settings( InConfig, GetName() ),
      History( Settings->HistoryLines )
{
    /* */
}

/**
 * Private
 */

Lumen::Runtime::TRuntimeResult<void> Lumen::DevConsole::FDevConsoleModule::OnStartImpl () noexcept
{
    LUMEN_TRY( Settings.GetStatus() );
    if ( not Settings->bEnabled )
    {
        LUMEN_LOG_DISPLAY( LogDevConsole, "The developer console is disabled (DevConsole.bEnabled)." );
        return {};
    }
    Advertise( Topics::Console::Output );
    Advertise( Topics::Console::Clear );
    Advertise( Topics::Console::PromptChanged, FConsolePrompt{} );
    Theme = Settings->Theme;
    Advertise( Topics::Console::ThemeChanged, FConsoleThemeChanged{ .Theme = Theme } );
    Prompt = FConsolePrompt{}.Text;
    Respond( Topics::Console::Execute, this, &FDevConsoleModule::OnExecute );
    Respond( Topics::Console::Complete, this, &FDevConsoleModule::OnComplete );
    Respond( Topics::Console::History, this, &FDevConsoleModule::OnHistory );
    Respond( Topics::Console::SetTheme, this, &FDevConsoleModule::OnSetTheme );
    Subscribe( Topics::Scripting::AttachedModChanged, this, &FDevConsoleModule::OnAttachedModChanged,
               Runtime::EBusTopicNeed::Optional );
    Subscribe( Topics::Frame::Input, this, &FDevConsoleModule::OnFrameInput, Runtime::EBusTopicNeed::Optional );

    if ( not Settings->HistoryFile.empty() )
    {
        const auto Loaded = History.Load( FileSystem, Filesystem::FPath( Settings->HistoryFile ) );
        if ( not Loaded )
        {
            LUMEN_LOG_WARNING( LogDevConsole, "Cannot read the console history '{}': {}.", Settings->HistoryFile,
                               Meta::EnumName( Loaded.Error() ) );
        }
    }
    bHistoryLoaded = true;

    if ( not LogSink.Initialize( Settings->LogQueueCapacity ) ) [[unlikely]]
    {
        const Bool bInvalidCapacity = Settings->LogQueueCapacity == 0U;
        return Runtime::RuntimeFailure(
            Runtime::ERuntimeStage::Init,
            bInvalidCapacity ? Runtime::ERuntimeErrorCode::InvalidDesc : Runtime::ERuntimeErrorCode::OutOfMemory,
            bInvalidCapacity
                ? "DevConsole.LogQueueCapacity must be greater than zero."
                : std::format( "Cannot allocate the DevConsole log queue ({} entries).", Settings->LogQueueCapacity ) );
    }

    LogRegistration = FLogger::GetInstance().AddSink( LogSink );
    PublishPrompt();
    LUMEN_LOG_DISPLAY( LogDevConsole, "Developer console ready." );
    return {};
}

/* */

void Lumen::DevConsole::FDevConsoleModule::OnStopImpl () noexcept
{
    LogRegistration.Reset();

    if ( bHistoryLoaded and not Settings->HistoryFile.empty() )
    {
        const auto Saved = History.Save( FileSystem, Filesystem::FPath( Settings->HistoryFile ) );
        if ( not Saved )
        {
            LUMEN_LOG_WARNING( LogDevConsole, "Cannot write the console history '{}': {}.", Settings->HistoryFile,
                               Meta::EnumName( Saved.Error() ) );
        }
    }
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FDevConsoleModule::OnExecute ( const Runtime::FBusRequestContext & /** InContext */,
                                                  const FString &InLine ) noexcept
{
    History.Add( InLine );
    PublishLines( EConsoleLineKind::Input, InLine );

    auto Transport =
        Request( Topics::Scripting::Execute,
                 Scripting::FScriptExecuteRequest{ .Mod = {}, .Source = InLine, .ChunkName = "console", .bAsExpression = true } );
    if ( not Transport )
    {
        auto Error = Script::MakeScriptFailure(
            Script::EScriptErrorCode::Unavailable,
            std::format( "Scripting.Execute is unavailable: {}.", Meta::EnumName( Transport.Error() ) ) );
        PublishLines( EConsoleLineKind::Error, Error.Error().Message );
        return Error;
    }

    auto Reply = std::move( *Transport );
    if ( not Reply )
    {
        PublishLines( EConsoleLineKind::Error, Reply.Error().Message );
        return MakeUnexpected( std::move( Reply ).Error() );
    }

    const FString Answer = FormatConsoleValue( ToConsoleValue( std::move( Reply->Values ) ) );
    if ( not Answer.empty() )
    {
        PublishLines( EConsoleLineKind::Result, Answer );
    }
    PublishPrompt();
    return Answer;
}

/* */

Lumen::TVector<Lumen::FString>
Lumen::DevConsole::FDevConsoleModule::OnComplete ( const Runtime::FBusRequestContext & /** InContext */,
                                                   const FString &InLine ) noexcept
{
    auto Reply = Request( Topics::Scripting::Complete, InLine );
    return Reply ? std::move( *Reply ) : TVector<FString>{};
}

/* */

Lumen::TVector<Lumen::FString>
Lumen::DevConsole::FDevConsoleModule::OnHistory ( const Runtime::FBusRequestContext & /** InContext */,
                                                  const FConsoleHistoryQuery & /** InQuery */ ) noexcept
{
    const TSpan<const FString> Lines = History.GetLines();
    return TVector<FString>( Lines.begin(), Lines.end() );
}

/* */

Lumen::Script::TScriptResult<Lumen::EConsoleTheme>
Lumen::DevConsole::FDevConsoleModule::OnSetTheme ( const Runtime::FBusRequestContext & /** InContext */,
                                                   const FConsoleThemeRequest &InRequest ) noexcept
{
    if ( not IsValidConsoleTheme( InRequest.Theme ) ) [[unlikely]]
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::InvalidArguments,
                                          std::format( "unknown console theme '{}': use Latte, Frappe, Macchiato or Mocha.",
                                                       Meta::EnumName( InRequest.Theme ) ) );
    }

    Theme = InRequest.Theme;
    Publish( Topics::Console::ThemeChanged, FConsoleThemeChanged{ .Theme = Theme } );
    return Theme;
}

/* */

void Lumen::DevConsole::FDevConsoleModule::OnAttachedModChanged ( const Scripting::FAttachedMod & /** InMod */ ) noexcept
{
    PublishPrompt();
}

/* */

void Lumen::DevConsole::FDevConsoleModule::OnFrameInput ( const Runtime::FBusFrameTick & /** InTick */ ) noexcept
{
    for ( UInt32 Drained = 0U; Drained < Settings->LogQueueCapacity; ++Drained )
    {
        const TOptional<FConsoleLogLine> Line = LogSink.Pop();
        if ( not Line )
        {
            break;
        }
        PublishLines( EConsoleLineKind::Log, Line->GetText() );
    }

    const UInt64 Dropped = LogSink.TakeDroppedCount();
    if ( Dropped > 0ULL )
    {
        PublishLines( EConsoleLineKind::Log,
                      std::format( "{} log messages were dropped: the console queue was full.", Dropped ) );
    }
}

/* */

void Lumen::DevConsole::FDevConsoleModule::PublishLines ( const EConsoleLineKind InKind, const FStringView InText ) noexcept
{
    FTextScanner Scanner( InText );
    do
    {
        const FTextLine Line = Scanner.ReadLine();
        Publish( Topics::Console::Output, FConsoleOutputLine{ .Kind = InKind, .Text = FString( Line.Text ) } );
    } while ( not Scanner.AtEnd() );
}

/* */

void Lumen::DevConsole::FDevConsoleModule::PublishPrompt () noexcept
{
    auto Reply = Request( Topics::Scripting::GetPrompt, Scripting::FScriptEmptyQuery{} );
    if ( not Reply or Reply->Text == Prompt )
    {
        return;
    }

    Prompt = std::move( Reply->Text );
    Publish( Topics::Console::PromptChanged, FConsolePrompt{ .Text = Prompt } );
}

/**
 * Registration
 */

LUMEN_REGISTER_ENGINE_PLUGIN( Lumen::DevConsole::FDevConsoleModule )

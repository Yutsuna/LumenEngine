/**
 * @file DevConsoleModule.cpp
 * @brief The developer console provider.
 */

#include <DevConsoleModule.hpp>

#include <Console/ConsoleRegistrar.hpp>

#include <Engine/EnginePlugin.hpp>

#include <Filesystem/Path.hpp>

#include <Logging/Logger.hpp>

#include <Meta/Reflection.hpp>

#include <Parser/Parser.hpp>

#include <String/TextScanner.hpp>

#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogDevConsole, "DevConsole" );

/**
 * Private
 */

namespace
{

/** @brief The answers of one line, one per line of text. */
Lumen::FString JoinAnswers ( const Lumen::TVector<Lumen::FString> &InAnswers ) noexcept
{
    Lumen::FString Text;
    for ( const Lumen::FString &Answer : InAnswers )
    {
        Text += Text.empty() ? "" : "\n";
        Text += Answer;
    }
    return Text;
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
    : FEngineModule( InBus ), FileSystem( InFileSystem ), Settings( ReadSettings( InConfig, GetName(), ConfigStatus ) ),
      ConfigDocument( Parser::Serialize( InConfig ) ), Interpreter( Registry, Settings.bShowCheats ),
      History( Settings.HistoryLines ), IntrospectionCommands( InBus, Registry, Interpreter ),
      ConfigCommands( Registry, Interpreter, ConfigDocument ), BusCommands( InBus, GetName() ), SessionCommands( Interpreter,
                                                                                                                 History,
                                                                                                                 InFileSystem,
                                                                                                                 [this] ()
{
    ClearOutput();
} )
{
    /* */
}

/**
 * Private
 */

Lumen::DevConsole::FDevConsoleConfig Lumen::DevConsole::FDevConsoleModule::ReadSettings (
    const Runtime::FEngineConfig &InConfig, const FStringView InPlugin, Runtime::TRuntimeResult<void> &OutStatus ) noexcept
{
    FDevConsoleConfig Settings;
    OutStatus = Runtime::ReadPluginConfig( InConfig, InPlugin, Settings );
    return Settings;
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::DevConsole::FDevConsoleModule::OnStartImpl () noexcept
{
    LUMEN_TRY( ConfigStatus );
    if ( not Settings.bEnabled )
    {
        LUMEN_LOG_DISPLAY( LogDevConsole, "The developer console is disabled (DevConsole.bEnabled)." );
        return {};
    }
    if ( not LogSink.Initialize( Settings.LogQueueCapacity ) ) [[unlikely]]
    {
        return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidDesc,
                                        "DevConsole.LogQueueCapacity must be greater than zero." );
    }

    Advertise( Topics::Console::Output );
    Advertise( Topics::Console::Clear );
    Advertise( Topics::Console::UnregisterOwner );
    Respond( Topics::Console::RegisterVariable, this, &FDevConsoleModule::OnRegisterVariable );
    Respond( Topics::Console::RegisterCommand, this, &FDevConsoleModule::OnRegisterCommand );
    Respond( Topics::Console::Execute, this, &FDevConsoleModule::OnExecute );
    Subscribe( Topics::Console::UnregisterOwner, this, &FDevConsoleModule::OnUnregisterOwner );
    Subscribe( Topics::Frame::Input, this, &FDevConsoleModule::OnFrameInput, Runtime::EBusTopicNeed::Optional );

    Runtime::FConsoleRegistrar Console{ GetProviderScope() };
    LUMEN_TRY( IntrospectionCommands.Register( Console ) );
    LUMEN_TRY( ConfigCommands.Register( Console ) );
    LUMEN_TRY( BusCommands.Register( Console ) );
    LUMEN_TRY( SessionCommands.Register( Console ) );

    if ( not Settings.HistoryFile.empty() )
    {
        const auto Loaded = History.Load( FileSystem, Filesystem::FPath( Settings.HistoryFile ) );
        if ( not Loaded )
        {
            LUMEN_LOG_WARNING( LogDevConsole, "Cannot read the console history '{}': {}.", Settings.HistoryFile,
                               Meta::EnumName( Loaded.Error() ) );
        }
    }

    /**
     * INFO: Attached last, once nothing can fail: a failed start leaves no sink behind.
     */
    LogRegistration = FLogger::GetInstance().AddSink( LogSink );
    LUMEN_LOG_DISPLAY( LogDevConsole, "Developer console ready." );
    return {};
}

/* */

void Lumen::DevConsole::FDevConsoleModule::OnStopImpl () noexcept
{
    /**
     * INFO: The sink goes first: releasing it waits for the log calls in flight, so nothing reaches it
     *       while the console is being emptied.
     */
    LogRegistration.Reset();

    /**
     * INFO: The builtins were registered with this very module: they are released now, while it still
     *       listens, since the automatic release goes out once its subscriptions are gone.
     */
    GetProviderScope().Release( Topics::Console::UnregisterOwner );

    if ( not Settings.HistoryFile.empty() )
    {
        const auto Saved = History.Save( FileSystem, Filesystem::FPath( Settings.HistoryFile ) );
        if ( not Saved )
        {
            LUMEN_LOG_WARNING( LogDevConsole, "Cannot write the console history '{}': {}.", Settings.HistoryFile,
                               Meta::EnumName( Saved.Error() ) );
        }
    }

    BusCommands.ReleaseAll();
    Registry.Clear();
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::DevConsole::FDevConsoleModule::OnRegisterVariable ( const Runtime::FBusRequestContext &InContext,
                                                           const FConsoleVariableRegistration &InRequest ) noexcept
{
    if ( InContext.Caller.empty() ) [[unlikely]]
    {
        return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidDesc,
                                        "A console variable is registered by a module, which names itself." );
    }
    return Registry.RegisterVariable( InContext.Caller, InRequest );
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::DevConsole::FDevConsoleModule::OnRegisterCommand ( const Runtime::FBusRequestContext &InContext,
                                                          const FConsoleCommandRegistration &InRequest ) noexcept
{
    if ( InContext.Caller.empty() ) [[unlikely]]
    {
        return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidDesc,
                                        "A console command is registered by a module, which names itself." );
    }
    return Registry.RegisterCommand( InContext.Caller, InRequest );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::DevConsole::FDevConsoleModule::OnExecute ( const Runtime::FBusRequestContext & /** InContext */,
                                                  const FString &InLine ) noexcept
{
    History.Add( InLine );
    PublishLines( EConsoleLineKind::Input, InLine );

    FConsoleExecution Execution = Interpreter.Execute( InLine );
    for ( const FString &Answer : Execution.Answers )
    {
        PublishLines( EConsoleLineKind::Result, Answer );
    }
    if ( Execution.Error )
    {
        PublishLines( EConsoleLineKind::Error, Execution.Error->Message );
        return MakeUnexpected( std::move( *Execution.Error ) );
    }
    return JoinAnswers( Execution.Answers );
}

/* */

void Lumen::DevConsole::FDevConsoleModule::OnUnregisterOwner ( const FServiceOwnerRelease &InOwner ) noexcept
{
    Registry.ReleaseOwner( InOwner.Owner );
}

/* */

void Lumen::DevConsole::FDevConsoleModule::OnFrameInput ( const Runtime::FBusFrameTick & /** InTick */ ) noexcept
{
    /**
     * INFO: At most one queue's worth per frame, so that a flood of messages cannot stall the frame.
     */
    for ( UInt32 Drained = 0U; Drained < Settings.LogQueueCapacity; ++Drained )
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

void Lumen::DevConsole::FDevConsoleModule::ClearOutput () noexcept
{
    Send( Topics::Console::Clear, FConsoleClear{} );
}

/**
 * Registration
 */

LUMEN_REGISTER_ENGINE_PLUGIN( Lumen::DevConsole::FDevConsoleModule )

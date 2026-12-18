/**
 * @file DevConsoleModuleTests.cpp
 * @brief Headless tests of the console provider: lines executed through the bus, as a view or a script would.
 */

#include <Filesystem/File.hpp>
#include <Filesystem/MemoryFileSystem.hpp>

#include <DevConsoleModule.hpp>

#include <Console/ConsoleRegistrar.hpp>
#include <Logging/Logger.hpp>
#include <Parser/ParserPath.hpp>
#include <Tests/UnitTest.hpp>

#include <Algo/Any.hpp>

namespace Lumen
{

LUMEN_LOG_DEFINE_CATEGORY( LogDevConsoleTest, "DevConsoleTest" );

namespace
{

    struct FDoubleRequest final
    {
        Int32 Value = 0;
    };

    struct FDoubleReply final
    {
        Int32 Doubled = 0;
    };

    inline constexpr Runtime::TBusRequestTopic<FDoubleRequest, FDoubleReply> DoubleTopic = {
        .Name = "Tests.Double",
    };

    struct FProbeLease final
    {
        Int32 Value = 42;
    };

    struct FLeaseRequest final
    {
        FProbeLease Lease;
    };

    struct FEmptyRequest final
    {
    };

    inline constexpr Runtime::TBusRequestTopic<FEmptyRequest, FProbeLease> LeaseTopic = {
        .Name = "Tests.Lease",
    };

    inline constexpr Runtime::TBusRequestTopic<FLeaseRequest, FDoubleReply> ConsumeLeaseTopic = {
        .Name = "Tests.ConsumeLease",
    };

    struct FGreetArguments final
    {
        FString Name;
    };

    /** @brief A module of the game: exposes what a console is for. */
    class FClientModule final : public Runtime::FEngineModule
    {
    public:

        explicit FClientModule ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Client" )
        {
            /* */
        }

        Float32 Speed         = 2.0F;
        Float32 Secret        = 1.0F;
        FString Name          = "Ada";
        TVector<Int32> Values = { 1, 2 };
        Runtime::TRuntimeResult<void> Registration{};

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Respond( DoubleTopic, this, &FClientModule::OnDouble );
            Respond( LeaseTopic, this, &FClientModule::OnLease );
            Respond( ConsumeLeaseTopic, this, &FClientModule::OnConsumeLease );

            Runtime::FConsoleRegistrar Console{ GetProviderScope() };
            Registration = Console.Variable( "Client.Speed", "Speed of the client.", this, &FClientModule::GetSpeed,
                                             &FClientModule::SetSpeed );
            if ( Registration )
            {
                Registration = Console.Variable( "Client.Secret", "Only with cheats.", this, &FClientModule::GetSecret,
                                                 &FClientModule::SetSecret, EConsoleFlags::Cheat );
            }
            if ( Registration )
            {
                Registration = Console.Variable( "Client.Name", "Name of the client.", this, &FClientModule::GetName,
                                                 &FClientModule::SetName );
            }
            if ( Registration )
            {
                Registration = Console.Variable( "Client.Values", "Values of the client.", this, &FClientModule::GetValues,
                                                 &FClientModule::SetValues );
            }
            if ( Registration )
            {
                Registration = Console.Command( "greet", "Greets someone.", this, &FClientModule::OnGreet );
            }
            return {};
        }

    private:

        [[nodiscard]] FDoubleReply OnDouble ( const Runtime::FBusRequestContext &, const FDoubleRequest &InRequest ) noexcept
        {
            return FDoubleReply{ .Doubled = InRequest.Value * 2 };
        }

        [[nodiscard]] FProbeLease OnLease ( const Runtime::FBusRequestContext &, const FEmptyRequest & ) noexcept
        {
            return FProbeLease{};
        }

        [[nodiscard]] FDoubleReply OnConsumeLease ( const Runtime::FBusRequestContext &, const FLeaseRequest &InRequest ) noexcept
        {
            return FDoubleReply{ .Doubled = InRequest.Lease.Value * 2 };
        }

        [[nodiscard]] FString GetName () const noexcept
        {
            return Name;
        }

        [[nodiscard]] Script::TScriptResult<void> SetName ( const FString &InValue ) noexcept
        {
            Name = InValue;
            return {};
        }

        [[nodiscard]] TVector<Int32> GetValues () const noexcept
        {
            return Values;
        }

        [[nodiscard]] Script::TScriptResult<void> SetValues ( const TVector<Int32> &InValue ) noexcept
        {
            Values = InValue;
            return {};
        }

        [[nodiscard]] Float32 GetSpeed () const noexcept
        {
            return Speed;
        }

        [[nodiscard]] Script::TScriptResult<void> SetSpeed ( const Float32 &InValue ) noexcept
        {
            Speed = InValue;
            return {};
        }

        [[nodiscard]] Float32 GetSecret () const noexcept
        {
            return Secret;
        }

        [[nodiscard]] Script::TScriptResult<void> SetSecret ( const Float32 &InValue ) noexcept
        {
            Secret = InValue;
            return {};
        }

        [[nodiscard]] Script::TScriptResult<FString> OnGreet ( const FGreetArguments &InArguments ) noexcept
        {
            return FString( "hello " ) + InArguments.Name;
        }
    };

    /* */

    /** @brief What a view is: it sends lines, and watches what the console says. */
    class FCallerModule final : public Runtime::FEngineModule
    {
    public:

        explicit FCallerModule ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Caller" )
        {
            /* */
        }

        struct FLine final
        {
            EConsoleLineKind Kind = EConsoleLineKind::Log;
            FString Text;
        };

        UInt32 ClearCount = 0U;
        TVector<FLine> Lines;

        /** @brief Runs one line like a view would: through Console.Execute. */
        [[nodiscard]] Script::TScriptResult<FString> Run ( const FStringView InLine )
        {
            auto Reply = Request( Topics::Console::Execute, FString( InLine ) );
            LUMEN_CHECK_HAS_VALUE( Reply );
            return Reply ? std::move( *Reply ) : Script::TScriptResult<FString>( FString{} );
        }

        [[nodiscard]] TVector<FString> ReadHistory ()
        {
            return Request( Topics::Console::History, FConsoleHistoryQuery{} ).ValueOr( TVector<FString>{} );
        }

        [[nodiscard]] Runtime::TRuntimeResult<void> Register ( const FConsoleScriptCommand &InCommand ) noexcept
        {
            return CallService( Topics::Console::RegisterScriptCommand, InCommand );
        }

        [[nodiscard]] Bool CanExecute () noexcept
        {
            return Request( Topics::Console::Execute, FString( "help" ) ).HasValue();
        }

        [[nodiscard]] Bool HasLine ( const EConsoleLineKind InKind, const FStringView InText ) const noexcept
        {
            return Algo::AnyOf( Lines, [&] ( const FLine &InLine ) noexcept -> Bool
            {
                return InLine.Kind == InKind and InLine.Text.find( InText ) != FString::npos;
            } );
        }

        void Tick () noexcept
        {
            Publish( Topics::Frame::Input, Runtime::FBusFrameTick{} );
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Subscribe( Topics::Console::Output, this, &FCallerModule::OnOutput, Runtime::EBusTopicNeed::Optional );
            Subscribe( Topics::Console::Clear, this, &FCallerModule::OnClear, Runtime::EBusTopicNeed::Optional );
            return {};
        }

    private:

        void OnOutput ( const FConsoleOutputLine &InLine ) noexcept
        {
            Lines.push_back( FLine{ .Kind = InLine.Kind, .Text = InLine.Text } );
        }

        void OnClear ( const FConsoleClear & ) noexcept
        {
            ++ClearCount;
        }
    };

    /* */

    /** @brief Another module claiming a name the client already owns. */
    class FRivalModule final : public Runtime::FEngineModule
    {
    public:

        explicit FRivalModule ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Rival" )
        {
            /* */
        }

        Runtime::TRuntimeResult<void> Registration{};

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Runtime::FConsoleRegistrar Console{ GetProviderScope() };
            Registration = Console.Variable( "client.speed", "Mine now.", this, &FRivalModule::GetValue );
            return {};
        }

    private:

        [[nodiscard]] Float32 GetValue () const noexcept
        {
            return 0.0F;
        }
    };

    /* */

    /** @brief What a script hands over: a function that keeps what it was called with. */
    class FRecordingFunction final : public Script::ICallable
    {
    public:

        TVector<Script::FValue> Arguments;
        Script::TScriptResult<Script::FValue> Answer{ Script::FValue::MakeNull() };

        [[nodiscard]] Script::TScriptResult<Script::FValue>
        Call ( const TSpan<const Script::FValue> InArguments ) noexcept override
        {
            Arguments.assign( InArguments.begin(), InArguments.end() );
            return Answer;
        }
    };

    /* */

    /** @brief The console and one client, started in the order the engine starts them. */
    struct FConsoleFixture
    {
        explicit FConsoleFixture ( const Bool bCheats = false, const Bool bEnabled = true )
        {
            Config.PluginConfigs = Parser::FParserValue::MakeObject();
            LUMEN_CHECK_HAS_VALUE(
                Parser::AssignPath( Config.PluginConfigs, "DevConsole.bShowCheats", Parser::FParserValue::MakeBool( bCheats ) ) );
            LUMEN_CHECK_HAS_VALUE(
                Parser::AssignPath( Config.PluginConfigs, "DevConsole.bEnabled", Parser::FParserValue::MakeBool( bEnabled ) ) );
            Console = MakeUnique<DevConsole::FDevConsoleModule>( Bus, Config, FileSystem );
            LUMEN_CHECK_HAS_VALUE( Console->OnStart() );
            LUMEN_CHECK_HAS_VALUE( Caller.OnStart() );
            LUMEN_CHECK_HAS_VALUE( Client.OnStart() );
            LUMEN_CHECK_HAS_VALUE( Client.Registration );
        }

        ~FConsoleFixture ()
        {
            Client.OnStop();
            Caller.OnStop();
            Console->OnStop();
        }

        Runtime::FEngineBus Bus;
        Runtime::FEngineConfig Config;
        Filesystem::FMemoryFileSystem FileSystem;
        TUniquePtr<DevConsole::FDevConsoleModule> Console;
        FCallerModule Caller{ Bus };
        FClientModule Client{ Bus };
    };

    [[nodiscard]] Bool Mentions ( const Script::FScriptError &InError, const FStringView InText ) noexcept
    {
        return InError.Message.find( InText ) != FString::npos;
    }

    /** @brief Refuses command registrations once, so a failed console start can be retried. */
    class FFlakyConsoleProvider final : public Runtime::FEngineModule
    {
    public:

        explicit FFlakyConsoleProvider ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Flaky" )
        {
            /* */
        }

        Bool bFailCommands = true;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Respond( Topics::Console::RegisterVariable, this, &FFlakyConsoleProvider::OnRegisterVariable );
            Respond( Topics::Console::RegisterCommand, this, &FFlakyConsoleProvider::OnRegisterCommand );
            return {};
        }

    private:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnRegisterVariable ( const Runtime::FBusRequestContext &,
                                                                         const FConsoleVariableRegistration & ) noexcept
        {
            return {};
        }

        [[nodiscard]] Runtime::TRuntimeResult<void> OnRegisterCommand ( const Runtime::FBusRequestContext &,
                                                                        const FConsoleCommandRegistration & ) noexcept
        {
            if ( bFailCommands )
            {
                return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::WiringError,
                                                "Injected command collision." );
            }
            return {};
        }
    };

} // namespace

namespace Script
{

    /** @brief A probe lease is a script object so the console stashes it under a handle. */
    template <> struct TObjectTraits<FProbeLease>
    {
        static constexpr FStringView Name = "ProbeLease";
    };

} // namespace Script

LUMEN_TEST( FDevConsoleModule_Variables, ReadAndWriteThroughALine )
{
    FConsoleFixture Fixture;

    const auto Read = Fixture.Caller.Run( "Client.Speed" );
    LUMEN_CHECK_HAS_VALUE( Read );
    LUMEN_CHECK_TRUE( Read->find( "Client.Speed = 2" ) != FString::npos );

    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "Client.Speed 7.5" ) );
    LUMEN_CHECK_EQ( Fixture.Client.Speed, 7.5F );

    const auto Refused = Fixture.Caller.Run( "Client.Speed fast" );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_TRUE( Refused.Error().Code == Script::EScriptErrorCode::TypeMismatch );
    LUMEN_CHECK_EQ( Fixture.Client.Speed, 7.5F );
}

LUMEN_TEST( FDevConsoleModule_Variables, NamesAreCaseInsensitive )
{
    FConsoleFixture Fixture;
    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "client.SPEED 3" ) );
    LUMEN_CHECK_EQ( Fixture.Client.Speed, 3.0F );
}

LUMEN_TEST( FDevConsoleModule_Variables, StringsKeepTheirTextAndStructuresParseAsLiterals )
{
    FConsoleFixture Fixture;

    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "Client.Name \"123\"" ) );
    LUMEN_CHECK_EQ( Fixture.Client.Name, "123" );

    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "Client.Name true" ) );
    LUMEN_CHECK_EQ( Fixture.Client.Name, "true" );

    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "set Client.Name \"Ada Lovelace\"" ) );
    LUMEN_CHECK_EQ( Fixture.Client.Name, "Ada Lovelace" );

    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "Client.Speed \"7.5\"" ) );
    LUMEN_CHECK_EQ( Fixture.Client.Speed, 7.5F );

    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "Client.Values [4, 5, 6]" ) );
    LUMEN_CHECK_TRUE( Fixture.Client.Values == TVector<Int32>( { 4, 5, 6 } ) );
}

LUMEN_TEST( FDevConsoleModule_Variables, CheatsAreRefusedUnlessEnabled )
{
    {
        FConsoleFixture Fixture;
        const auto Refused = Fixture.Caller.Run( "Client.Secret 5" );
        LUMEN_CHECK_HAS_ERROR( Refused );
        LUMEN_CHECK_TRUE( Refused.Error().Code == Script::EScriptErrorCode::PermissionDenied );
        LUMEN_CHECK_EQ( Fixture.Client.Secret, 1.0F );
    }
    {
        FConsoleFixture Fixture( true );
        LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "Client.Secret 5" ) );
        LUMEN_CHECK_EQ( Fixture.Client.Secret, 5.0F );
    }
}

LUMEN_TEST( FDevConsoleModule_Variables, ExtraValuesAreRefused )
{
    FConsoleFixture Fixture;
    const auto Refused = Fixture.Caller.Run( "Client.Speed 1 2" );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_TRUE( Refused.Error().Code == Script::EScriptErrorCode::InvalidArguments );
}

LUMEN_TEST( FDevConsoleModule_Commands, RunWithTheirArguments )
{
    FConsoleFixture Fixture;
    const auto Answer = Fixture.Caller.Run( "greet Ada" );
    LUMEN_CHECK_HAS_VALUE( Answer );
    LUMEN_CHECK_EQ( *Answer, "hello Ada" );

    const auto Quoted = Fixture.Caller.Run( "greet \"Ada Lovelace\"" );
    LUMEN_CHECK_HAS_VALUE( Quoted );
    LUMEN_CHECK_EQ( *Quoted, "hello Ada Lovelace" );

    const auto TooMany = Fixture.Caller.Run( "greet Ada Lovelace" );
    LUMEN_CHECK_HAS_ERROR( TooMany );
    LUMEN_CHECK_TRUE( TooMany.Error().Code == Script::EScriptErrorCode::InvalidArguments );
}

LUMEN_TEST( FDevConsoleModule_Lines, UnknownNamesSuggestTheClosestOnes )
{
    FConsoleFixture Fixture;
    const auto Refused = Fixture.Caller.Run( "Client.Spee" );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_TRUE( Refused.Error().Code == Script::EScriptErrorCode::UnknownName );
    LUMEN_CHECK_TRUE( Mentions( Refused.Error(), "Client.Speed" ) );

    const auto Nothing = Fixture.Caller.Run( "zzz" );
    LUMEN_CHECK_HAS_ERROR( Nothing );
    LUMEN_CHECK_TRUE( Mentions( Nothing.Error(), "help" ) );
}

LUMEN_TEST( FDevConsoleModule_Lines, StatementsRunInOrderAndStopAtTheFirstError )
{
    FConsoleFixture Fixture;
    const auto Answer = Fixture.Caller.Run( "echo \"a b\" ; echo c" );
    LUMEN_CHECK_HAS_VALUE( Answer );
    LUMEN_CHECK_EQ( *Answer, "a b\nc" );

    const auto Failed = Fixture.Caller.Run( "Client.Speed 9 ; nope ; Client.Speed 11" );
    LUMEN_CHECK_HAS_ERROR( Failed );
    LUMEN_CHECK_EQ( Fixture.Client.Speed, 9.0F );
}

LUMEN_TEST( FDevConsoleModule_Output, PublishesTheEchoTheAnswersAndTheErrors )
{
    FConsoleFixture Fixture;
    static_cast<void>( Fixture.Caller.Run( "echo \"one\ntwo\"" ) );
    static_cast<void>( Fixture.Caller.Run( "nope" ) );

    const TVector<FCallerModule::FLine> Expected = {
        { .Kind = EConsoleLineKind::Input, .Text = "echo \"one" },
        { .Kind = EConsoleLineKind::Input, .Text = "two\"" },
        { .Kind = EConsoleLineKind::Result, .Text = "one" },
        { .Kind = EConsoleLineKind::Result, .Text = "two" },
        { .Kind = EConsoleLineKind::Input, .Text = "nope" },
        { .Kind = EConsoleLineKind::Error, .Text = "unknown command or variable 'nope' (try 'help')" },
    };
    LUMEN_CHECK_EQ( Fixture.Caller.Lines.size(), Expected.size() );
    for ( USize Index = 0ULL; Index < Fixture.Caller.Lines.size() and Index < Expected.size(); ++Index )
    {
        LUMEN_CHECK_TRUE( Fixture.Caller.Lines[Index].Kind == Expected[Index].Kind );
        LUMEN_CHECK_EQ( Fixture.Caller.Lines[Index].Text, Expected[Index].Text );
    }
}

LUMEN_TEST( FDevConsoleModule_Output, ClearSendsTheClearCommand )
{
    FConsoleFixture Fixture;
    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "clear" ) );
    LUMEN_CHECK_EQ( Fixture.Caller.ClearCount, 1U );
}

LUMEN_TEST( FDevConsoleModule_Output, RelaysTheLogOnTheNextFrame )
{
    /** NOTE: Synchronous logging, so the message has reached the sink when the call returns. */
    FLogger::GetInstance().Shutdown();
    {
        FConsoleFixture Fixture;
        LUMEN_LOG_DISPLAY( LogDevConsoleTest, "marker-{}", 42 );
        LUMEN_CHECK_FALSE( Fixture.Caller.HasLine( EConsoleLineKind::Log, "marker-42" ) );

        Fixture.Caller.Tick();
        LUMEN_CHECK_TRUE( Fixture.Caller.HasLine( EConsoleLineKind::Log, "marker-42" ) );
        LUMEN_CHECK_TRUE( Fixture.Caller.HasLine( EConsoleLineKind::Log, "DevConsoleTest" ) );
    }
    FLogger::GetInstance().Initialize();
}

LUMEN_TEST( FDevConsoleModule_Registry, ACollisionNamesTheOwner )
{
    FConsoleFixture Fixture;
    FRivalModule Rival( Fixture.Bus );
    LUMEN_CHECK_HAS_VALUE( Rival.OnStart() );
    LUMEN_CHECK_HAS_ERROR( Rival.Registration );
    LUMEN_CHECK_TRUE( Rival.Registration.Error().Message.find( "Client" ) != FString::npos );
    Rival.OnStop();

    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "Client.Speed" ) );
}

LUMEN_TEST( FDevConsoleModule_Registry, EntriesDisappearWhenTheirOwnerStops )
{
    FConsoleFixture Fixture;
    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "greet Ada" ) );

    Fixture.Client.OnStop();
    const auto Gone = Fixture.Caller.Run( "greet Ada" );
    LUMEN_CHECK_HAS_ERROR( Gone );
    LUMEN_CHECK_TRUE( Gone.Error().Code == Script::EScriptErrorCode::UnknownName );
    LUMEN_CHECK_FALSE( Fixture.Caller.Run( "Client.Speed" ).HasValue() );
}

LUMEN_TEST( FDevConsoleModule_Disabled, AnswersNothingAndRefusesNoRegistration )
{
    FConsoleFixture Fixture( false, false );
    LUMEN_CHECK_HAS_VALUE( Fixture.Client.Registration );
    LUMEN_CHECK_FALSE( Fixture.Caller.CanExecute() );
}

LUMEN_TEST( FDevConsoleModule_Disabled, PreservesTheHistoryFileOnStop )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineConfig Config;
    Config.PluginConfigs = Parser::FParserValue::MakeObject();
    LUMEN_CHECK_HAS_VALUE(
        Parser::AssignPath( Config.PluginConfigs, "DevConsole.bEnabled", Parser::FParserValue::MakeBool( false ) ) );
    LUMEN_CHECK_HAS_VALUE(
        Parser::AssignPath( Config.PluginConfigs, "DevConsole.HistoryFile", Parser::FParserValue::MakeString( "history.txt" ) ) );
    Filesystem::FMemoryFileSystem FileSystem;
    LUMEN_CHECK_HAS_VALUE( FileSystem.AddFile( "history.txt", "echo previous\n" ) );

    DevConsole::FDevConsoleModule Console( Bus, Config, FileSystem );
    LUMEN_CHECK_HAS_VALUE( Console.OnStart() );
    Console.OnStop();

    const auto Content = Filesystem::FFile::ReadAllText( FileSystem, Filesystem::FPath( "history.txt" ) );
    LUMEN_CHECK_HAS_VALUE( Content );
    LUMEN_CHECK_EQ( *Content, "echo previous\n" );
}

LUMEN_TEST( FDevConsoleModule_Start, RetriesAfterAFailedBuiltinRegistration )
{
    Runtime::FEngineBus Bus;
    Runtime::FEngineConfig Config;
    Config.PluginConfigs = Parser::FParserValue::MakeObject();
    Filesystem::FMemoryFileSystem FileSystem;

    FFlakyConsoleProvider Provider( Bus );
    LUMEN_CHECK_HAS_VALUE( Provider.OnStart() );

    DevConsole::FDevConsoleModule Console( Bus, Config, FileSystem );
    LUMEN_CHECK_HAS_ERROR( Console.OnStart() );

    Provider.bFailCommands = false;
    LUMEN_CHECK_HAS_VALUE( Console.OnStart() );
    Console.OnStop();
    Provider.OnStop();
}

LUMEN_TEST( FDevConsoleModule_Builtins, HelpAndListShowWhatModulesRegistered )
{
    FConsoleFixture Fixture;

    const auto Overview = Fixture.Caller.Run( "help" );
    LUMEN_CHECK_HAS_VALUE( Overview );
    LUMEN_CHECK_TRUE( Overview->find( "greet" ) != FString::npos );
    LUMEN_CHECK_TRUE( Overview->find( "Client.Speed" ) != FString::npos );

    const auto Detail = Fixture.Caller.Run( "help greet" );
    LUMEN_CHECK_HAS_VALUE( Detail );
    LUMEN_CHECK_TRUE( Detail->find( "Greets someone." ) != FString::npos );

    const auto Listed = Fixture.Caller.Run( "list client." );
    LUMEN_CHECK_HAS_VALUE( Listed );
    LUMEN_CHECK_TRUE( Listed->find( "Client.Speed" ) != FString::npos );
    LUMEN_CHECK_TRUE( Listed->find( "greet" ) == FString::npos );
}

LUMEN_TEST( FDevConsoleModule_Builtins, GetReadsTheConfigAndSetRefusesWhatNeedsARestart )
{
    FConsoleFixture Fixture;

    const auto Read = Fixture.Caller.Run( "get RenderingConfig.MaxFrameRate" );
    LUMEN_CHECK_HAS_VALUE( Read );
    LUMEN_CHECK_TRUE( Read->find( "60" ) != FString::npos );

    const auto Restart = Fixture.Caller.Run( "set RenderingConfig.WindowWidth 800" );
    LUMEN_CHECK_HAS_ERROR( Restart );
    LUMEN_CHECK_TRUE( Restart.Error().Code == Script::EScriptErrorCode::RequiresRestart );
    LUMEN_CHECK_TRUE( Mentions( Restart.Error(), "RenderingConfig.WindowWidth" ) );

    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "set Client.Speed 4" ) );
    LUMEN_CHECK_EQ( Fixture.Client.Speed, 4.0F );

    const auto Unknown = Fixture.Caller.Run( "get Not.A.Path" );
    LUMEN_CHECK_HAS_ERROR( Unknown );
    LUMEN_CHECK_TRUE( Unknown.Error().Code == Script::EScriptErrorCode::UnknownName );
}

LUMEN_TEST( FDevConsoleModule_Builtins, HistoryNumbersTheExecutedLines )
{
    FConsoleFixture Fixture;
    static_cast<void>( Fixture.Caller.Run( "echo first" ) );
    static_cast<void>( Fixture.Caller.Run( "echo second" ) );

    const auto Shown = Fixture.Caller.Run( "history" );
    LUMEN_CHECK_HAS_VALUE( Shown );
    LUMEN_CHECK_TRUE( Shown->find( "echo first" ) != FString::npos );
    LUMEN_CHECK_TRUE( Shown->find( "echo second" ) != FString::npos );
    LUMEN_CHECK_TRUE( Shown->find( "echo first" ) < Shown->find( "echo second" ) );
}

LUMEN_TEST( FDevConsoleModule_Builtins, ExecRunsAFileSkippingCommentsAndNamesTheFailingLine )
{
    FConsoleFixture Fixture;
    LUMEN_CHECK_HAS_VALUE( Fixture.FileSystem.AddFile( "ok.cfg", "// a comment\n\n# another\necho one\nClient.Speed 6\n" ) );
    LUMEN_CHECK_HAS_VALUE( Fixture.FileSystem.AddFile( "bad.cfg", "echo fine\nnope\necho never\n" ) );
    LUMEN_CHECK_HAS_VALUE( Fixture.FileSystem.AddFile( "loop.cfg", "exec loop.cfg\n" ) );

    const auto Done = Fixture.Caller.Run( "exec ok.cfg" );
    LUMEN_CHECK_HAS_VALUE( Done );
    LUMEN_CHECK_TRUE( Done->find( "one" ) != FString::npos );
    LUMEN_CHECK_EQ( Fixture.Client.Speed, 6.0F );

    const auto Failed = Fixture.Caller.Run( "exec bad.cfg" );
    LUMEN_CHECK_HAS_ERROR( Failed );
    LUMEN_CHECK_TRUE( Mentions( Failed.Error(), "bad.cfg:2" ) );
    LUMEN_CHECK_TRUE( Failed.Error().Code == Script::EScriptErrorCode::UnknownName );

    const auto Missing = Fixture.Caller.Run( "exec absent.cfg" );
    LUMEN_CHECK_HAS_ERROR( Missing );

    const auto Looping = Fixture.Caller.Run( "exec loop.cfg" );
    LUMEN_CHECK_HAS_ERROR( Looping );
    LUMEN_CHECK_TRUE( Looping.Error().Code == Script::EScriptErrorCode::Rejected );
}

LUMEN_TEST( FDevConsoleModule_Call, SendsARequestByNameAndPrintsItsReply )
{
    FConsoleFixture Fixture;

    const auto Answer = Fixture.Caller.Run( "call Tests.Double {\"Value\": 21}" );
    LUMEN_CHECK_HAS_VALUE( Answer );
    LUMEN_CHECK_TRUE( Answer->find( "42" ) != FString::npos );

    const auto Insensitive = Fixture.Caller.Run( "call tests.double {\"Value\": 4}" );
    LUMEN_CHECK_HAS_VALUE( Insensitive );
    LUMEN_CHECK_TRUE( Insensitive->find( "8" ) != FString::npos );

    const auto Invalid = Fixture.Caller.Run( "call Tests.Double {\"Value\": \"many\"}" );
    LUMEN_CHECK_HAS_ERROR( Invalid );

    const auto Unknown = Fixture.Caller.Run( "call Tests.Nothing" );
    LUMEN_CHECK_HAS_ERROR( Unknown );
    LUMEN_CHECK_TRUE( Unknown.Error().Code == Script::EScriptErrorCode::UnknownName );
}

LUMEN_TEST( FDevConsoleModule_Call, HandlesListAndReleaseRefuseWhatDoesNotExist )
{
    FConsoleFixture Fixture;
    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "handles" ) );

    const auto Refused = Fixture.Caller.Run( "release #1" );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_TRUE( Refused.Error().Code == Script::EScriptErrorCode::UnknownName );
}

LUMEN_TEST( FDevConsoleModule_Call, StashesAReturnedLeaseAndResolvesItInALaterCallUntilReleased )
{
    FConsoleFixture Fixture;

    const auto Created = Fixture.Caller.Run( "call Tests.Lease" );
    LUMEN_CHECK_HAS_VALUE( Created );
    LUMEN_CHECK_TRUE( Created->starts_with( "#1" ) );

    const auto Listed = Fixture.Caller.Run( "handles" );
    LUMEN_CHECK_HAS_VALUE( Listed );
    LUMEN_CHECK_TRUE( Listed->find( "#1" ) != FString::npos );
    LUMEN_CHECK_TRUE( Listed->find( "ProbeLease" ) != FString::npos );

    const auto Consumed = Fixture.Caller.Run( "call Tests.ConsumeLease {\"Lease\": \"#1\"}" );
    LUMEN_CHECK_HAS_VALUE( Consumed );
    LUMEN_CHECK_TRUE( Consumed->find( "84" ) != FString::npos );

    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "release #1" ) );
    const auto Empty = Fixture.Caller.Run( "handles" );
    LUMEN_CHECK_HAS_VALUE( Empty );
    LUMEN_CHECK_EQ( *Empty, "no object is kept" );

    const auto Stale = Fixture.Caller.Run( "call Tests.ConsumeLease {\"Lease\": \"#1\"}" );
    LUMEN_CHECK_HAS_ERROR( Stale );
    LUMEN_CHECK_TRUE( Stale.Error().Code == Script::EScriptErrorCode::TypeMismatch );
}

LUMEN_TEST( FDevConsoleModule_Call, MalformedJsonPayloadReportsItsSyntaxError )
{
    FConsoleFixture Fixture;
    const auto Malformed = Fixture.Caller.Run( "call Tests.Double {\"Value\": }" );
    LUMEN_CHECK_HAS_ERROR( Malformed );
    LUMEN_CHECK_EQ( Malformed.Error().Code, Script::EScriptErrorCode::InvalidArguments );
    LUMEN_CHECK_FALSE( Mentions( Malformed.Error(), "TypeMismatch" ) );
}

LUMEN_TEST( FDevConsoleModule_History, AnswersTheExecutedLinesOldestFirst )
{
    FConsoleFixture Fixture;
    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "greet Ada" ) );
    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "Client.Speed" ) );

    const TVector<FString> Lines = Fixture.Caller.ReadHistory();
    LUMEN_CHECK_EQ( Lines.size(), 2ULL );
    LUMEN_CHECK_EQ( Lines[0], FString( "greet Ada" ) );
    LUMEN_CHECK_EQ( Lines[1], FString( "Client.Speed" ) );
}

LUMEN_TEST( FDevConsoleModule_ScriptCommands, CallTheFunctionWithOneValuePerArgument )
{
    FConsoleFixture Fixture;
    const TSharedRef<FRecordingFunction> Function = MakeShared<FRecordingFunction>();
    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Register( { .Name = "rainbow", .Help = "Colours.", .Run = Function } ) );

    /** NOTE: A function that returns nothing prints nothing. */
    const auto Silent = Fixture.Caller.Run( "rainbow 3 fast {\"X\":1}" );
    LUMEN_CHECK_HAS_VALUE( Silent );
    LUMEN_CHECK_TRUE( Silent->empty() );
    LUMEN_CHECK_EQ( Function->Arguments.size(), 3ULL );
    LUMEN_CHECK_TRUE( Function->Arguments[0].Kind == Parser::EValueKind::Integer );
    LUMEN_CHECK_EQ( Function->Arguments[1].Text, FString( "fast" ) );
    LUMEN_CHECK_TRUE( Function->Arguments[2].Kind == Parser::EValueKind::Object );

    Function->Answer = Script::FValue::MakeString( "done" );
    LUMEN_CHECK_EQ( *Fixture.Caller.Run( "rainbow" ), FString( "done" ) );
    LUMEN_CHECK_TRUE( Function->Arguments.empty() );

    Function->Answer = Script::MakeScriptFailure( Script::EScriptErrorCode::RuntimeError, "no sphere" );
    LUMEN_CHECK_TRUE( Mentions( Fixture.Caller.Run( "rainbow" ).Error(), "no sphere" ) );
}

LUMEN_TEST( FDevConsoleModule_ScriptCommands, LastAsLongAsTheirOwner )
{
    FConsoleFixture Fixture;
    const TSharedRef<FRecordingFunction> Function = MakeShared<FRecordingFunction>();
    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Register( { .Name = "rainbow", .Help = "Colours.", .Run = Function } ) );
    LUMEN_CHECK_TRUE( Fixture.Bus.Send( Topics::Console::UnregisterOwner, FServiceOwnerRelease{ .Owner = "Caller" } ) );

    LUMEN_CHECK_TRUE( Fixture.Caller.Run( "rainbow" ).Error().Code == Script::EScriptErrorCode::UnknownName );
    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "greet Ada" ) );
}

LUMEN_TEST( FDevConsoleModule_ScriptCommands, NeedANameAFunctionAndAnOwner )
{
    FConsoleFixture Fixture;
    const TSharedRef<FRecordingFunction> Function = MakeShared<FRecordingFunction>();
    LUMEN_CHECK_HAS_ERROR( Fixture.Caller.Register( { .Name = "", .Help = "", .Run = Function } ) );
    LUMEN_CHECK_HAS_ERROR( Fixture.Caller.Register( { .Name = "rainbow", .Help = "", .Run = {} } ) );
    LUMEN_CHECK_HAS_ERROR( Fixture.Caller.Register( { .Name = "client.speed", .Help = "", .Run = Function } ) );

    const auto Anonymous = Fixture.Bus.Request( Topics::Console::RegisterScriptCommand,
                                                FConsoleScriptCommand{ .Name = "rainbow", .Help = "", .Run = Function } );
    LUMEN_CHECK_HAS_VALUE( Anonymous );
    LUMEN_CHECK_HAS_ERROR( *Anonymous );
    LUMEN_CHECK_TRUE( Anonymous->Error().Message.find( "Console.RegisterScriptCommand" ) != FString::npos );
}

} // namespace Lumen

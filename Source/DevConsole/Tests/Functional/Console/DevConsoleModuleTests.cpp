/**
 * @file DevConsoleModuleTests.cpp
 * @brief Headless tests of direct Lua execution through Console.Execute.
 */

#include <DevConsoleModule.hpp>

#include <ScriptingModule.hpp>

#include <Algo/Any.hpp>
#include <HAL/PlatformTime.hpp>
#include <Logging/Logger.hpp>
#include <Parser/ParserPath.hpp>
#include <Tests/UnitTest.hpp>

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

    class FClientModule final : public Runtime::FEngineModule
    {
    public:

        explicit FClientModule ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Client" )
        {
            /* */
        }

        FString LastCaller;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Respond( DoubleTopic, this, &FClientModule::OnDouble );
            return {};
        }

    private:

        [[nodiscard]] FDoubleReply OnDouble ( const Runtime::FBusRequestContext &InContext,
                                              const FDoubleRequest &InRequest ) noexcept
        {
            LastCaller = InContext.Caller;
            return FDoubleReply{ .Doubled = InRequest.Value * 2 };
        }
    };

    class FCallerModule final : public Runtime::FEngineModule
    {
    public:

        explicit FCallerModule ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Caller" )
        {
            /* */
        }

        UInt32 ClearCount   = 0U;
        UInt32 ThemeChanges = 0U;
        FString Prompt;
        EConsoleTheme Theme = EConsoleTheme::Mocha;
        TVector<FConsoleOutputLine> Lines;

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

        [[nodiscard]] TVector<FString> Complete ( const FStringView InLine )
        {
            return Request( Topics::Console::Complete, FString( InLine ) ).ValueOr( TVector<FString>{} );
        }

        [[nodiscard]] Bool HasLine ( const EConsoleLineKind InKind, const FStringView InText ) const noexcept
        {
            return Algo::AnyOf( Lines, [InKind, InText] ( const FConsoleOutputLine &InLine ) noexcept
            {
                return InLine.Kind == InKind and InLine.Text == InText;
            } );
        }

        void TickInput ()
        {
            Publish( Topics::Frame::Input, Runtime::FBusFrameTick{} );
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Subscribe( Topics::Console::Output, this, &FCallerModule::OnOutput, Runtime::EBusTopicNeed::Optional );
            Subscribe( Topics::Console::Clear, this, &FCallerModule::OnClear, Runtime::EBusTopicNeed::Optional );
            Subscribe( Topics::Console::PromptChanged, this, &FCallerModule::OnPrompt, Runtime::EBusTopicNeed::Optional );
            Subscribe( Topics::Console::ThemeChanged, this, &FCallerModule::OnTheme, Runtime::EBusTopicNeed::Optional );
            return {};
        }

    private:

        void OnOutput ( const FConsoleOutputLine &InLine ) noexcept
        {
            Lines.push_back( InLine );
        }

        void OnClear ( const FConsoleClear & ) noexcept
        {
            ++ClearCount;
        }

        void OnPrompt ( const FConsolePrompt &InPrompt ) noexcept
        {
            Prompt = InPrompt.Text;
        }

        void OnTheme ( const FConsoleThemeChanged &InTheme ) noexcept
        {
            Theme = InTheme.Theme;
            ++ThemeChanges;
        }
    };

    struct FConsoleFixture
    {
        explicit FConsoleFixture ( const Bool bInEnabled = true, const FStringView InTheme = {} )
        {
            Config.PluginConfigs = Parser::FParserValue::MakeObject();
            LUMEN_CHECK_HAS_VALUE(
                Parser::AssignPath( Config.PluginConfigs, "DevConsole.bEnabled", Parser::FParserValue::MakeBool( bInEnabled ) ) );
            if ( not InTheme.empty() )
            {
                LUMEN_CHECK_HAS_VALUE( Parser::AssignPath( Config.PluginConfigs, "DevConsole.Theme",
                                                           Parser::FParserValue::MakeString( FString( InTheme ) ) ) );
            }
            Scripting = MakeUnique<Scripting::FScriptingModule>( Bus, Config );
            Console   = MakeUnique<DevConsole::FDevConsoleModule>( Bus, Config );
            LUMEN_CHECK_HAS_VALUE( Scripting->OnStart() );
            LUMEN_CHECK_HAS_VALUE( Console->OnStart() );
            LUMEN_CHECK_HAS_VALUE( Client.OnStart() );
            LUMEN_CHECK_HAS_VALUE( Caller.OnStart() );
        }

        ~FConsoleFixture ()
        {
            Caller.OnStop();
            Client.OnStop();
            Console->OnStop();
            Scripting->OnStop();
        }

        Runtime::FEngineBus Bus;
        Runtime::FEngineConfig Config;
        TUniquePtr<Scripting::FScriptingModule> Scripting;
        TUniquePtr<DevConsole::FDevConsoleModule> Console;
        FClientModule Client{ Bus };
        FCallerModule Caller{ Bus };
    };

} // namespace

LUMEN_TEST( DevConsoleModule, ExpressionsStatementsAndStateUseLuaDirectly )
{
    FConsoleFixture Fixture;

    const auto Sum = Fixture.Caller.Run( "1 + 2" );
    LUMEN_CHECK_HAS_VALUE( Sum );
    LUMEN_CHECK_EQ( *Sum, FString( "3" ) );

    LUMEN_CHECK_EQ( *Fixture.Caller.Run( "Answer = 21" ), FString{} );
    const auto Doubled = Fixture.Caller.Run( "Answer * 2" );
    LUMEN_CHECK_HAS_VALUE( Doubled );
    LUMEN_CHECK_EQ( *Doubled, FString( "42" ) );

    const auto Several = Fixture.Caller.Run( "return 1, 'two'" );
    LUMEN_CHECK_HAS_VALUE( Several );
    LUMEN_CHECK_TRUE( Several->find( "two" ) != FString::npos );
    LUMEN_CHECK_TRUE( Several->starts_with( "[" ) );
}

LUMEN_TEST( DevConsoleModule, LuaErrorsArePublishedAndACallRunsOnce )
{
    FConsoleFixture Fixture;

    const auto Broken = Fixture.Caller.Run( "x = = 1" );
    LUMEN_CHECK_HAS_ERROR( Broken );
    LUMEN_CHECK_TRUE( Fixture.Caller.HasLine( EConsoleLineKind::Error, Broken.Error().Message ) );

    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "Count = 0" ) );
    LUMEN_CHECK_HAS_ERROR( Fixture.Caller.Run( "(function () Count = Count + 1 error('boom') end)()" ) );
    const auto Count = Fixture.Caller.Run( "Count" );
    LUMEN_CHECK_HAS_VALUE( Count );
    LUMEN_CHECK_EQ( *Count, FString( "1" ) );

    LUMEN_CHECK_HAS_ERROR( Fixture.Caller.Run( "echo('no builtin')" ) );
    LUMEN_CHECK_HAS_ERROR( Fixture.Caller.Run( "help()" ) );
}

LUMEN_TEST( DevConsoleModule, PrintAndTheGeneratedApiAreOrdinaryLua )
{
    FConsoleFixture Fixture;

    LUMEN_CHECK_EQ( *Fixture.Caller.Run( "print('hello', 42)" ), FString{} );
    LUMEN_CHECK_TRUE( Fixture.Caller.HasLine( EConsoleLineKind::Result, "hello\t42" ) );

    const auto Doubled = Fixture.Caller.Run( "Lumen.Tests.Double{ Value = 4 }.Doubled" );
    LUMEN_CHECK_HAS_VALUE( Doubled );
    LUMEN_CHECK_EQ( *Doubled, FString( "8" ) );
    LUMEN_CHECK_EQ( Fixture.Client.LastCaller, FString( "Console" ) );

    const auto Table = Fixture.Caller.Run( "{ Value = 4, Items = { 1, 2 } }" );
    LUMEN_CHECK_HAS_VALUE( Table );
    LUMEN_CHECK_TRUE( Table->find( "\"Value\": 4" ) != FString::npos );
}

LUMEN_TEST( DevConsoleModule, CompletionPromptAndHistoryComeFromTheRepl )
{
    FConsoleFixture Fixture;
    LUMEN_CHECK_EQ( Fixture.Caller.Prompt, FString( "lua>" ) );
    LUMEN_CHECK_TRUE( Algo::AnyOf( Fixture.Caller.Complete( "Lum" ), [] ( const FString &InCandidate )
    {
        return InCandidate == "Lumen";
    } ) );
    LUMEN_CHECK_TRUE( Algo::AnyOf( Fixture.Caller.Complete( "x = Lumen.Te" ), [] ( const FString &InCandidate )
    {
        return InCandidate == "x = Lumen.Tests";
    } ) );

    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "First = 1" ) );
    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "First + 1" ) );
    const TVector<FString> History = Fixture.Caller.ReadHistory();
    LUMEN_CHECK_EQ( History.size(), 2ULL );
    LUMEN_CHECK_EQ( History[0], FString( "First = 1" ) );
    LUMEN_CHECK_EQ( History[1], FString( "First + 1" ) );
}

LUMEN_TEST( DevConsoleModule, ClearIsAnOrdinaryServiceCall )
{
    FConsoleFixture Fixture;
    LUMEN_CHECK_HAS_VALUE( Fixture.Caller.Run( "Lumen.Console.Clear {}" ) );
    LUMEN_CHECK_EQ( Fixture.Caller.ClearCount, 1U );
}

LUMEN_TEST( DevConsoleModule, ThemeStartsConfiguredAndChangesLive )
{
    FConsoleFixture Fixture( true, "Frappe" );
    LUMEN_CHECK_TRUE( Fixture.Caller.Theme == EConsoleTheme::Frappe );
    LUMEN_CHECK_EQ( Fixture.Caller.ThemeChanges, 1U );
    LUMEN_CHECK_TRUE( Algo::AnyOf( Fixture.Caller.Complete( "Lumen.Console.SetT" ), [] ( const FString &InCandidate ) noexcept
    {
        return InCandidate == "Lumen.Console.SetTheme";
    } ) );

    const auto Applied = Fixture.Caller.Run( "Lumen.Console.SetTheme { Theme = 'latte' }" );
    LUMEN_CHECK_HAS_VALUE( Applied );
    LUMEN_CHECK_EQ( *Applied, FString( "Latte" ) );
    LUMEN_CHECK_TRUE( Fixture.Caller.Theme == EConsoleTheme::Latte );
    LUMEN_CHECK_EQ( Fixture.Caller.ThemeChanges, 2U );

    const auto Unknown = Fixture.Caller.Run( "Lumen.Console.SetTheme { Theme = 'Elephant' }" );
    LUMEN_CHECK_HAS_ERROR( Unknown );
    LUMEN_CHECK_TRUE( Unknown.Error().Code == Script::EScriptErrorCode::TypeMismatch );
    LUMEN_CHECK_TRUE( Fixture.Caller.Theme == EConsoleTheme::Latte );
    LUMEN_CHECK_EQ( Fixture.Caller.ThemeChanges, 2U );

    const auto OutOfRange = Fixture.Caller.Run( "Lumen.Console.SetTheme { Theme = 99 }" );
    LUMEN_CHECK_HAS_ERROR( OutOfRange );
    LUMEN_CHECK_TRUE( OutOfRange.Error().Code == Script::EScriptErrorCode::InvalidArguments );
    LUMEN_CHECK_TRUE( Fixture.Caller.Theme == EConsoleTheme::Latte );
    LUMEN_CHECK_EQ( Fixture.Caller.ThemeChanges, 2U );
}

LUMEN_TEST( DevConsoleModule, LogsAreRelayedOnTheNextInputFrame )
{
    FConsoleFixture Fixture;
    LUMEN_LOG_DISPLAY( LogDevConsoleTest, "Console log relay" );
    Bool bRelayed = false;
    for ( UInt32 Attempt = 0U; Attempt < 100U and not bRelayed; ++Attempt )
    {
        HAL::FPlatformTime::Sleep( 0.001 );
        Fixture.Caller.TickInput();
        bRelayed = Algo::AnyOf( Fixture.Caller.Lines, [] ( const FConsoleOutputLine &InLine )
        {
            return InLine.Kind == EConsoleLineKind::Log and InLine.Text.find( "Console log relay" ) != FString::npos;
        } );
    }
    LUMEN_CHECK_TRUE( bRelayed );
}

LUMEN_TEST( DevConsoleModule, DisabledConsoleAnswersNothing )
{
    FConsoleFixture Fixture( false );
    LUMEN_CHECK_HAS_ERROR( Fixture.Bus.Request( Topics::Console::Execute, FString( "1 + 2" ) ) );
}

} // namespace Lumen

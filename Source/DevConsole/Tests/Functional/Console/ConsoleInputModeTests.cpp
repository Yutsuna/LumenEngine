/**
 * @file ConsoleInputModeTests.cpp
 * @brief Raw-line commands and the input mode: a line taken as written, `.exit`, the prompt and Tab completion.
 */

#include <Filesystem/File.hpp>
#include <Filesystem/MemoryFileSystem.hpp>

#include <DevConsoleModule.hpp>

#include <Console/ConsoleRegistrar.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    /** @brief A module with one raw-line command, like the script one: it answers the text it was given. */
    class FRawModule final : public Runtime::FEngineModule
    {
    public:

        explicit FRawModule ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "Raw" )
        {
            /* */
        }

        FString Prompt = "raw>";

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Runtime::FConsoleRegistrar Console{ GetProviderScope() };
            return Console.RawCommand( "raw", "Answers its text.", this, &FRawModule::OnText, &FRawModule::GetPrompt,
                                       &FRawModule::Complete );
        }

    private:

        [[nodiscard]] Script::TScriptResult<Script::FValue> OnText ( const FStringView InText ) noexcept
        {
            return Script::FValue::MakeString( FString( "got:" ) + FString( InText ) );
        }

        [[nodiscard]] FString GetPrompt () const noexcept
        {
            return Prompt;
        }

        void Complete ( const FStringView InText, TVector<FString> &OutCompletions ) const noexcept
        {
            if ( InText.starts_with( "he" ) )
            {
                OutCompletions.emplace_back( "hello" );
            }
        }
    };

    /* */

    /** @brief What a view is: it sends lines, asks for completions and follows the prompt. */
    class FViewModule final : public Runtime::FEngineModule
    {
    public:

        explicit FViewModule ( Runtime::FEngineBus &InBus ) noexcept : FEngineModule( InBus, "View" )
        {
            /* */
        }

        FString Prompt;

        [[nodiscard]] Script::TScriptResult<FString> Run ( const FStringView InLine )
        {
            auto Reply = Request( Topics::Console::Execute, FString( InLine ) );
            LUMEN_CHECK_HAS_VALUE( Reply );
            return Reply ? std::move( *Reply ) : Script::TScriptResult<FString>( FString{} );
        }

        [[nodiscard]] TVector<FString> Complete ( const FStringView InLine )
        {
            auto Reply = Request( Topics::Console::Complete, FString( InLine ) );
            LUMEN_CHECK_HAS_VALUE( Reply );
            return Reply ? std::move( *Reply ) : TVector<FString>{};
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Subscribe( Topics::Console::PromptChanged, this, &FViewModule::OnPrompt, Runtime::EBusTopicNeed::Optional );
            return {};
        }

    private:

        void OnPrompt ( const FConsolePrompt &InPrompt ) noexcept
        {
            Prompt = InPrompt.Text;
        }
    };

    /* */

    struct FInputModeFixture
    {
        FInputModeFixture ()
        {
            Console = MakeUnique<DevConsole::FDevConsoleModule>( Bus, Config, FileSystem );
            LUMEN_CHECK_HAS_VALUE( Console->OnStart() );
            LUMEN_CHECK_HAS_VALUE( View.OnStart() );
            LUMEN_CHECK_HAS_VALUE( Raw.OnStart() );
        }

        ~FInputModeFixture ()
        {
            if ( bRawRunning )
            {
                Raw.OnStop();
            }
            View.OnStop();
            Console->OnStop();
        }

        void StopRaw () noexcept
        {
            Raw.OnStop();
            bRawRunning = false;
        }

        Runtime::FEngineBus Bus;
        Runtime::FEngineConfig Config;
        Filesystem::FMemoryFileSystem FileSystem;
        TUniquePtr<DevConsole::FDevConsoleModule> Console;
        FViewModule View{ Bus };
        FRawModule Raw{ Bus };
        Bool bRawRunning = true;
    };

} // namespace

LUMEN_TEST( FConsoleInputMode, ARawCommandTakesTheRestOfTheLineAsWritten )
{
    FInputModeFixture Fixture;

    const auto Answer = Fixture.View.Run( "raw a; b \"c\" x=1 {not json" );
    LUMEN_CHECK_HAS_VALUE( Answer );
    LUMEN_CHECK_EQ( *Answer, FString( "got:a; b \"c\" x=1 {not json" ) );
    LUMEN_CHECK_EQ( Fixture.View.Prompt, FString( ">" ) );
}

LUMEN_TEST( FConsoleInputMode, ARawCommandMustStartTheLine )
{
    FInputModeFixture Fixture;

    const auto Refused = Fixture.View.Run( "help ; raw x" );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_TRUE( Refused.Error().Message.find( "must start the line" ) != FString::npos );
}

LUMEN_TEST( FConsoleInputMode, TypedAloneItTakesOverTheLinesUntilExit )
{
    FInputModeFixture Fixture;

    const auto Entered = Fixture.View.Run( "raw" );
    LUMEN_CHECK_HAS_VALUE( Entered );
    LUMEN_CHECK_TRUE( Entered->find( ".exit" ) != FString::npos );
    LUMEN_CHECK_EQ( Fixture.View.Prompt, FString( "raw>" ) );

    /** NOTE: In the mode a line is script, not a console statement: `help` is text, quotes and ';' stay. */
    const auto Line = Fixture.View.Run( "help ; \"x\"" );
    LUMEN_CHECK_HAS_VALUE( Line );
    LUMEN_CHECK_EQ( *Line, FString( "got:help ; \"x\"" ) );

    Fixture.Raw.Prompt = "raw:2>";
    LUMEN_CHECK_HAS_VALUE( Fixture.View.Run( "again" ) );
    LUMEN_CHECK_EQ( Fixture.View.Prompt, FString( "raw:2>" ) );

    const auto Left = Fixture.View.Run( "  .exit " );
    LUMEN_CHECK_HAS_VALUE( Left );
    LUMEN_CHECK_TRUE( Left->find( "left the raw mode" ) != FString::npos );
    LUMEN_CHECK_EQ( Fixture.View.Prompt, FString( ">" ) );

    const auto Help = Fixture.View.Run( "help raw" );
    LUMEN_CHECK_HAS_VALUE( Help );
    LUMEN_CHECK_TRUE( Help->find( "Answers its text" ) != FString::npos );
}

LUMEN_TEST( FConsoleInputMode, TheModeEndsWithTheModuleThatOwnsItsCommand )
{
    FInputModeFixture Fixture;
    LUMEN_CHECK_HAS_VALUE( Fixture.View.Run( "raw" ) );
    LUMEN_CHECK_EQ( Fixture.View.Prompt, FString( "raw>" ) );

    Fixture.StopRaw();
    LUMEN_CHECK_EQ( Fixture.View.Prompt, FString( ">" ) );

    /** NOTE: Back in the console: this is a console line again, and it has no `raw` to run. */
    const auto Line = Fixture.View.Run( "raw x" );
    LUMEN_CHECK_HAS_ERROR( Line );
    LUMEN_CHECK_TRUE( Line.Error().Code == Script::EScriptErrorCode::UnknownName );
}

LUMEN_TEST( FConsoleInputMode, TabCompletesNamesAndWhatTheCommandOffers )
{
    FInputModeFixture Fixture;

    const TVector<FString> Names = Fixture.View.Complete( "  ra" );
    LUMEN_CHECK_EQ( Names.size(), 1ULL );
    LUMEN_CHECK_EQ( Names.front(), FString( "  raw" ) );

    const TVector<FString> Text = Fixture.View.Complete( "raw  he" );
    LUMEN_CHECK_EQ( Text.size(), 1ULL );
    LUMEN_CHECK_EQ( Text.front(), FString( "raw  hello" ) );

    LUMEN_CHECK_TRUE( Fixture.View.Complete( "raw x" ).empty() );

    LUMEN_CHECK_HAS_VALUE( Fixture.View.Run( "raw" ) );
    const TVector<FString> InMode = Fixture.View.Complete( "he" );
    LUMEN_CHECK_EQ( InMode.size(), 1ULL );
    LUMEN_CHECK_EQ( InMode.front(), FString( "hello" ) );
}

} // namespace Lumen

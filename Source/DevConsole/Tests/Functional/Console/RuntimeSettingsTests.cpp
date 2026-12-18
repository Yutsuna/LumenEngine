/**
 * @file RuntimeSettingsTests.cpp
 * @brief The Runtime's own console surface, driven through a real headless run with the console plugin composed.
 */

#include <Engine/EngineModule.hpp>
#include <Engine/EngineRuntime.hpp>
#include <Parser/ParserPath.hpp>
#include <Services/ConsoleService.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    /** @brief What the driver saw; owned by the test because the Runtime destroys its modules when the run ends. */
    struct FDriverLog final
    {
        TVector<Script::TScriptResult<FString>> Answers;
        UInt64 QuitFrame = 0ULL;
    };

    /** @brief A client module issuing console lines at chosen frames, the way a view or a script would. */
    class FDriverModule final : public Runtime::FEngineModule
    {
    public:

        FDriverModule ( Runtime::FEngineBus &InBus, FDriverLog &InOutLog ) noexcept
            : FEngineModule( InBus, "Driver" ), Log( InOutLog )
        {
            /* */
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Subscribe( Topics::Frame::Update, this, &FDriverModule::OnUpdate );
            return {};
        }

    private:

        void Run ( const FStringView InLine ) noexcept
        {
            auto Reply = Request( Topics::Console::Execute, FString( InLine ) );
            Log.Answers.push_back( Reply ? std::move( *Reply ) : Script::TScriptResult<FString>( FString{} ) );
        }

        void OnUpdate ( const Runtime::FBusFrameTick & ) noexcept
        {
            ++Frame;
            if ( Frame == 1ULL )
            {
                Run( "RenderingConfig.MaxFrameRate" );        /* 0 */
                Run( "RuntimeConfig.MaxFrameTime 0" );        /* 1: refused */
                Run( "RuntimeConfig.MaxFrameTime 0.25" );     /* 2 */
                Run( "RuntimeConfig.MaxFrameTime" );          /* 3 */
                Run( "set RenderingConfig.WindowWidth 800" ); /* 4: not live */
                Run( "stat" );                                /* 5 */
            }
            else if ( Frame == 2ULL )
            {
                Run( "RenderingConfig.MaxFrameRate 50" ); /* 6 */
                Run( "RenderingConfig.MaxFrameRate" );    /* 7 */
            }
            else if ( Frame == 12ULL )
            {
                Log.QuitFrame = Frame;
                Run( "quit" ); /* 8 */
            }
        }

        FDriverLog &Log;
        UInt64 Frame = 0ULL;
    };

    /* */

    [[nodiscard]] Runtime::FEngineConfig MakeHeadlessConfig () noexcept
    {
        Runtime::FEngineConfig Config;
        Config.RuntimeConfig.bHeadless      = true;
        Config.RuntimeConfig.MaxFrames      = 1000ULL;
        Config.RenderingConfig.MaxFrameRate = 0U;
        return Config;
    }

} // namespace

LUMEN_TEST( RuntimeSettings, TheConsoleEditsTheLoopAndQuitEndsTheRun )
{
    FDriverLog Log;
    Runtime::FEngineRuntime Engine( MakeHeadlessConfig() );
    LUMEN_CHECK_HAS_VALUE( Engine.AddModule( MakeUnique<FDriverModule>( Engine.GetBus(), Log ) ) );

    auto Summary = Engine.Run();
    LUMEN_CHECK_HAS_VALUE( Summary );
    LUMEN_CHECK_EQ( Log.Answers.size(), 9ULL );
    if ( Log.Answers.size() != 9ULL )
    {
        return;
    }

    /** NOTE: Variables answer under their configuration path, with the value the loop is running with. */
    LUMEN_CHECK_HAS_VALUE( Log.Answers[0] );
    LUMEN_CHECK_EQ( *Log.Answers[0], FString( "RenderingConfig.MaxFrameRate = 0" ) );

    LUMEN_CHECK_HAS_ERROR( Log.Answers[1] );
    LUMEN_CHECK_TRUE( Log.Answers[1].Error().Code == Script::EScriptErrorCode::InvalidArguments );

    LUMEN_CHECK_HAS_VALUE( Log.Answers[2] );
    LUMEN_CHECK_HAS_VALUE( Log.Answers[3] );
    LUMEN_CHECK_EQ( *Log.Answers[3], FString( "RuntimeConfig.MaxFrameTime = 0.25" ) );

    LUMEN_CHECK_HAS_ERROR( Log.Answers[4] );
    LUMEN_CHECK_TRUE( Log.Answers[4].Error().Code == Script::EScriptErrorCode::RequiresRestart );

    LUMEN_CHECK_HAS_VALUE( Log.Answers[5] );
    LUMEN_CHECK_TRUE( Log.Answers[5]->find( "FrameCount" ) != FString::npos );

    LUMEN_CHECK_HAS_VALUE( Log.Answers[6] );
    LUMEN_CHECK_HAS_VALUE( Log.Answers[7] );
    LUMEN_CHECK_EQ( *Log.Answers[7], FString( "RenderingConfig.MaxFrameRate = 50" ) );

    LUMEN_CHECK_HAS_VALUE( Log.Answers[8] );

    /**
     * NOTE: quit ended the run at its own frame, long before MaxFrames, and the live 50 Hz cap held the
     *       eleven frames since it was set to at least 0.2 s (a lower bound: pacing never releases early).
     */
    if ( Summary )
    {
        LUMEN_CHECK_EQ( Summary->FrameCount, Log.QuitFrame );
        LUMEN_CHECK_TRUE( Summary->bInterrupted );
        LUMEN_CHECK_TRUE( Summary->ElapsedSeconds >= 0.2 );
    }
}

LUMEN_TEST( RuntimeSettings, TheRuntimeRegistersNothingWithoutAConsole )
{
    Runtime::FEngineConfig Config  = MakeHeadlessConfig();
    Config.PluginConfigs           = Parser::FParserValue::MakeObject();
    Config.RuntimeConfig.MaxFrames = 3ULL;
    LUMEN_CHECK_HAS_VALUE(
        Parser::AssignPath( Config.PluginConfigs, "DevConsole.bEnabled", Parser::FParserValue::MakeBool( false ) ) );

    FDriverLog Log;
    Runtime::FEngineRuntime Engine( std::move( Config ) );
    LUMEN_CHECK_HAS_VALUE( Engine.AddModule( MakeUnique<FDriverModule>( Engine.GetBus(), Log ) ) );

    /** NOTE: The run still succeeds: the registrations are optional and degrade to no-ops. */
    LUMEN_CHECK_HAS_VALUE( Engine.Run() );
}

} // namespace Lumen

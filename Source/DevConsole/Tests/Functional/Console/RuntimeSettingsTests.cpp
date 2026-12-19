/**
 * @file RuntimeSettingsTests.cpp
 * @brief Runtime services driven through real Lua and directly through the bus in a headless run.
 */

#include <Engine/EngineModule.hpp>
#include <Engine/EngineRuntime.hpp>
#include <Parser/ParserPath.hpp>
#include <Services/ConsoleService.hpp>
#include <Services/RuntimeService.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    struct FDriverLog final
    {
        TVector<Script::TScriptResult<FString>> Answers;
        TOptional<Runtime::FRuntimeLoopSettings> DirectSettings;
        UInt64 QuitFrame = 0ULL;
    };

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

        void ReadDirectly () noexcept
        {
            const auto Reply = Request( Topics::Runtime::GetLoopSettings, Runtime::FRuntimeServiceQuery{} );
            if ( Reply )
            {
                Log.DirectSettings.Emplace( *Reply );
            }
        }

        void OnUpdate ( const Runtime::FBusFrameTick & ) noexcept
        {
            ++Frame;
            if ( Frame == 1ULL )
            {
                ReadDirectly();
                Run( "(Lumen.Runtime.GetLoopSettings {}).MaxFrameRate" );
                Run( "Lumen.Runtime.SetLoopSettings { MaxFrameRate = 0, MaxFrameTime = 0 }" );
                Run( "Lumen.Runtime.SetLoopSettings { MaxFrameRate = 0, MaxFrameTime = 0.25 }" );
                Run( "(Lumen.Runtime.GetLoopSettings {}).MaxFrameTime" );
                Run( "Lumen.Runtime.GetStatistics {}" );
            }
            else if ( Frame == 2ULL )
            {
                Run( "Lumen.Runtime.SetLoopSettings { MaxFrameRate = 50, MaxFrameTime = 0.25 }" );
                Run( "(Lumen.Runtime.GetLoopSettings {}).MaxFrameRate" );
            }
            else if ( Frame == 12ULL )
            {
                Log.QuitFrame = Frame;
                Run( "Lumen.Engine.ExitRequested {}" );
            }
        }

        FDriverLog &Log;
        UInt64 Frame = 0ULL;
    };

    [[nodiscard]] Runtime::FEngineConfig MakeHeadlessConfig () noexcept
    {
        Runtime::FEngineConfig Config;
        Config.RuntimeConfig.bHeadless      = true;
        Config.RuntimeConfig.MaxFrames      = 1000ULL;
        Config.RenderingConfig.MaxFrameRate = 0U;
        return Config;
    }

} // namespace

LUMEN_TEST( RuntimeSettings, LuaEditsTheLoopAndExitRequestedEndsTheRun )
{
    FDriverLog Log;
    Runtime::FEngineRuntime Engine( MakeHeadlessConfig() );
    LUMEN_CHECK_HAS_VALUE( Engine.AddModule( MakeUnique<FDriverModule>( Engine.GetBus(), Log ) ) );

    auto Summary = Engine.Run();
    LUMEN_CHECK_HAS_VALUE( Summary );
    LUMEN_CHECK_EQ( Log.Answers.size(), 8ULL );
    if ( Log.Answers.size() != 8ULL )
    {
        return;
    }

    LUMEN_CHECK_EQ( *Log.Answers[0], FString( "0" ) );
    LUMEN_CHECK_HAS_ERROR( Log.Answers[1] );
    LUMEN_CHECK_TRUE( Log.Answers[1].Error().Code == Script::EScriptErrorCode::InvalidArguments );
    LUMEN_CHECK_HAS_VALUE( Log.Answers[2] );
    LUMEN_CHECK_EQ( *Log.Answers[3], FString( "0.25" ) );
    LUMEN_CHECK_HAS_VALUE( Log.Answers[4] );
    LUMEN_CHECK_TRUE( Log.Answers[4]->find( "FrameCount" ) != FString::npos );
    LUMEN_CHECK_HAS_VALUE( Log.Answers[5] );
    LUMEN_CHECK_EQ( *Log.Answers[6], FString( "50" ) );
    LUMEN_CHECK_HAS_VALUE( Log.Answers[7] );

    if ( Summary )
    {
        LUMEN_CHECK_EQ( Summary->FrameCount, Log.QuitFrame );
        LUMEN_CHECK_TRUE( Summary->bInterrupted );
        LUMEN_CHECK_TRUE( Summary->ElapsedSeconds >= 0.2 );
    }
}

LUMEN_TEST( RuntimeSettings, ServicesRemainAvailableWithoutAConsole )
{
    Runtime::FEngineConfig Config  = MakeHeadlessConfig();
    Config.PluginConfigs           = Parser::FParserValue::MakeObject();
    Config.RuntimeConfig.MaxFrames = 3ULL;
    LUMEN_CHECK_HAS_VALUE(
        Parser::AssignPath( Config.PluginConfigs, "DevConsole.bEnabled", Parser::FParserValue::MakeBool( false ) ) );

    FDriverLog Log;
    Runtime::FEngineRuntime Engine( std::move( Config ) );
    LUMEN_CHECK_HAS_VALUE( Engine.AddModule( MakeUnique<FDriverModule>( Engine.GetBus(), Log ) ) );
    LUMEN_CHECK_HAS_VALUE( Engine.Run() );
    LUMEN_CHECK_TRUE( Log.DirectSettings.HasValue() );
    LUMEN_CHECK_EQ( Log.DirectSettings->MaxFrameRate, 0U );
}

} // namespace Lumen

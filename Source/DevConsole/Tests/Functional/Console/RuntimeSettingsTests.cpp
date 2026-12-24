/**
 * @file RuntimeSettingsTests.cpp
 * @brief Runtime services driven through real Lua and directly through the bus in a headless run.
 */

#include <Engine/EngineModule.hpp>
#include <Engine/EngineRuntime.hpp>
#include <Filesystem/File.hpp>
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
                Run( "Lumen.Debug.GetStat( 'Memory.ProcessBytes' ) > 0" );
                Run( "Lumen.Debug.GetStats {}.Frame.FrameRate == nil" );
                Run( "Lumen.Debug.GetStat( 'Frame.Fps' )" );
                Run( "Lumen.Debug.FindStats { Names = { 'Memory.*' } }" );
                Run( "Lumen.Debug.DisplayInfo { Level = 3 }.Level" );
                Run( "Lumen.Debug.DisplayInfo { Level = 5 }" );
                Run( "Lumen.Debug.Sampled:Subscribe( function( Stats ) LastTickRate = Stats.Frame.TickRate end )" );
            }
            else if ( Frame == 2ULL )
            {
                Run( "Lumen.Runtime.SetLoopSettings { MaxFrameRate = 50, MaxFrameTime = 0.25 }" );
                Run( "(Lumen.Runtime.GetLoopSettings {}).MaxFrameRate" );
                Run( "Lumen.Debug.StartCapture { Name = '../Settings' }" );
                Run( "Lumen.Debug.CaptureFinished:Subscribe( function( Result ) Finished = Result end )" );
                Run( "CaptureFile = Lumen.Debug.StartCapture { Name = 'RuntimeSettingsTests', Period = 0.1 }" );
            }
            else if ( Frame == 12ULL )
            {
                Log.QuitFrame = Frame;
                Run( "LastTickRate > 0" );
                Run( "Lumen.Debug.StopCapture {}.SampleCount > 0" );
                Run( "Lumen.Debug.StopCapture {}" );
                Run( "Finished.File == CaptureFile and Finished.Summary['Frame.TickRate'].Min > 0" );
                Run( "CaptureFile" );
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
        Config.DebugConfig.SamplePeriod     = 0.05;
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
    LUMEN_CHECK_EQ( Log.Answers.size(), 22ULL );
    if ( Log.Answers.size() != 22ULL )
    {
        return;
    }

    LUMEN_CHECK_EQ( *Log.Answers[0], FString( "0" ) );
    LUMEN_CHECK_HAS_ERROR( Log.Answers[1] );
    LUMEN_CHECK_TRUE( Log.Answers[1].Error().Code == Script::EScriptErrorCode::InvalidArguments );
    LUMEN_CHECK_HAS_VALUE( Log.Answers[2] );
    LUMEN_CHECK_EQ( *Log.Answers[3], FString( "0.25" ) );

    /** NOTE: Headless, nothing is presented: the image rate is nil, never 0. */
    LUMEN_CHECK_EQ( *Log.Answers[4], FString( "true" ) );
    LUMEN_CHECK_EQ( *Log.Answers[5], FString( "true" ) );
    LUMEN_CHECK_HAS_ERROR( Log.Answers[6] );
    LUMEN_CHECK_TRUE( Log.Answers[6].Error().Message.find( "Frame.Fps" ) != FString::npos );
    LUMEN_CHECK_TRUE( Log.Answers[7]->find( "Memory.SystemTotalBytes" ) != FString::npos );
    LUMEN_CHECK_EQ( *Log.Answers[8], FString( "3" ) );
    LUMEN_CHECK_HAS_ERROR( Log.Answers[9] );
    LUMEN_CHECK_HAS_VALUE( Log.Answers[10] );

    LUMEN_CHECK_HAS_VALUE( Log.Answers[11] );
    LUMEN_CHECK_EQ( *Log.Answers[12], FString( "50" ) );
    LUMEN_CHECK_HAS_ERROR( Log.Answers[13] );
    LUMEN_CHECK_HAS_VALUE( Log.Answers[14] );
    LUMEN_CHECK_HAS_VALUE( Log.Answers[15] );
    LUMEN_CHECK_EQ( *Log.Answers[16], FString( "true" ) );

    LUMEN_CHECK_EQ( *Log.Answers[17], FString( "true" ) );
    LUMEN_CHECK_HAS_ERROR( Log.Answers[18] );
    LUMEN_CHECK_EQ( *Log.Answers[19], FString( "true" ) );
    LUMEN_CHECK_HAS_VALUE( Filesystem::FFile::Delete( Filesystem::FPath( *Log.Answers[20] ) ) );
    LUMEN_CHECK_HAS_VALUE( Log.Answers[21] );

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

/**
 * @file EngineRuntimeTests.cpp
 * @brief Functional tests for the headless Runtime frame loop.
 */

#include <Engine/EngineRuntime.hpp>
#include <Tests/UnitTest.hpp>

#include <limits>

namespace Lumen
{

namespace
{
    struct FPhaseRecorder
    {
        TVector<Int32> Order;

        void OnInput ( const Runtime::FBusFrameTick & ) noexcept
        {
            Order.push_back( 1 );
        }
        void OnUpdate ( const Runtime::FBusFrameTick & ) noexcept
        {
            Order.push_back( 2 );
        }
        void OnPreRender ( const Runtime::FBusFrameTick & ) noexcept
        {
            Order.push_back( 3 );
        }
    };

    struct FExitOnUpdate
    {
        Runtime::FEngineBus *Bus = nullptr;

        void OnUpdate ( const Runtime::FBusFrameTick & ) noexcept
        {
            Bus->Publish( Topics::Engine::ExitRequested, Runtime::FBusExitRequested{} );
        }
    };

    [[nodiscard]] Runtime::FEngineConfig MakeHeadlessConfig () noexcept
    {
        Runtime::FEngineConfig Config;
        Config.RuntimeConfig.bHeadless      = true;
        Config.RenderingConfig.MaxFrameRate = 0U;
        return Config;
    }
} // namespace

LUMEN_TEST( FEngineRuntime_Headless, PublishesOrderedPhasesAndHonorsMaxFrames )
{
    Runtime::FEngineConfig Config  = MakeHeadlessConfig();
    Config.RuntimeConfig.MaxFrames = 3ULL;
    Runtime::FEngineRuntime Engine( Config );
    LUMEN_CHECK_HAS_VALUE( Engine.Start() );

    FPhaseRecorder Recorder;
    FSubscription Input  = Engine.GetBus().Subscribe<&FPhaseRecorder::OnInput>( Topics::Frame::Input, &Recorder, "Test" );
    FSubscription Update = Engine.GetBus().Subscribe<&FPhaseRecorder::OnUpdate>( Topics::Frame::Update, &Recorder, "Test" );
    FSubscription PreRender =
        Engine.GetBus().Subscribe<&FPhaseRecorder::OnPreRender>( Topics::Frame::PreRender, &Recorder, "Test" );

    auto Ran = Engine.Run();
    LUMEN_CHECK_HAS_VALUE( Ran );
    LUMEN_CHECK_EQ( Ran->FrameCount, 3ULL );
    LUMEN_CHECK_FALSE( Ran->bInterrupted );
    LUMEN_CHECK_EQ( Recorder.Order.size(), 9ULL );
    for ( USize Index = 0ULL; Index < Recorder.Order.size(); Index += 3ULL )
    {
        LUMEN_CHECK_EQ( Recorder.Order[Index], 1 );
        LUMEN_CHECK_EQ( Recorder.Order[Index + 1ULL], 2 );
        LUMEN_CHECK_EQ( Recorder.Order[Index + 2ULL], 3 );
    }
}

LUMEN_TEST( FEngineRuntime_Headless, StopsOnExitTopic )
{
    Runtime::FEngineConfig Config = MakeHeadlessConfig();
    Runtime::FEngineRuntime Engine( Config );
    LUMEN_CHECK_HAS_VALUE( Engine.Start() );
    Engine.GetBus().Advertise( Topics::Engine::ExitRequested, "Test" );

    FExitOnUpdate Exit{ &Engine.GetBus() };
    FSubscription Update = Engine.GetBus().Subscribe<&FExitOnUpdate::OnUpdate>( Topics::Frame::Update, &Exit, "Test" );
    auto Ran             = Engine.Run();
    LUMEN_CHECK_HAS_VALUE( Ran );
    LUMEN_CHECK_EQ( Ran->FrameCount, 1ULL );
    LUMEN_CHECK_TRUE( Ran->bInterrupted );
}

LUMEN_TEST( FEngineRuntime_Lifecycle, RejectsRestartAfterStop )
{
    Runtime::FEngineRuntime Engine( MakeHeadlessConfig() );
    LUMEN_CHECK_HAS_VALUE( Engine.Start() );
    Engine.Stop();

    const auto Restarted = Engine.Start();
    LUMEN_CHECK_HAS_ERROR( Restarted );
    LUMEN_CHECK_EQ( Restarted.Error().Code, Runtime::ERuntimeErrorCode::InvalidState );
}

LUMEN_TEST( FEngineRuntime_Config, RejectsInvalidMouseSensitivity )
{
    Runtime::FEngineConfig Negative       = MakeHeadlessConfig();
    Negative.InputConfig.MouseSensitivity = -1.0F;
    Runtime::FEngineRuntime NegativeEngine( Negative );
    const Runtime::TRuntimeResult<void> NegativeStarted = NegativeEngine.Start();
    LUMEN_CHECK_HAS_ERROR( NegativeStarted );
    LUMEN_CHECK_EQ( NegativeStarted.Error().Code, Runtime::ERuntimeErrorCode::InvalidState );

    Runtime::FEngineConfig NotFinite       = MakeHeadlessConfig();
    NotFinite.InputConfig.MouseSensitivity = std::numeric_limits<Float32>::quiet_NaN();
    Runtime::FEngineRuntime NotFiniteEngine( NotFinite );
    const Runtime::TRuntimeResult<void> NotFiniteStarted = NotFiniteEngine.Start();
    LUMEN_CHECK_HAS_ERROR( NotFiniteStarted );
    LUMEN_CHECK_EQ( NotFiniteStarted.Error().Code, Runtime::ERuntimeErrorCode::InvalidState );
}

} // namespace Lumen

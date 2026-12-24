/**
 * @file DebugServiceTests.cpp
 * @brief Functional tests of the Debug provider: alone on a bus, then in a headless engine.
 */

#include <Engine/EngineModule.hpp>
#include <Engine/EngineRuntime.hpp>
#include <Engine/Modules/EngineDebugModule.hpp>
#include <Filesystem/File.hpp>
#include <HAL/PlatformTime.hpp>
#include <Parser/Parser.hpp>
#include <Script/ScriptMarshal.hpp>
#include <Services/DebugService.hpp>
#include <Tests/UnitTest.hpp>

#include <limits>

namespace Lumen
{

namespace
{

    struct FDisplayRecorder final
    {
        TVector<FDebugDisplay> Displays;

        void Receive ( const FDebugDisplay &InDisplay ) noexcept
        {
            Displays.push_back( InDisplay );
        }
    };

    /* */

    struct FSampleRecorder final
    {
        TVector<FDebugStats> Samples;

        void Receive ( const FDebugStats &InStats ) noexcept
        {
            Samples.push_back( InStats );
        }
    };

    /* */

    struct FCaptureRecorder final
    {
        TVector<FDebugCaptureResult> Results;

        void Receive ( const FDebugCaptureResult &InResult ) noexcept
        {
            Results.push_back( InResult );
        }
    };

    /* */

    /** @brief The provider alone: each Tick is a sample, and no other service answers. */
    struct FDebugFixture final
    {
        explicit FDebugFixture ( const UInt32 InDisplayLevel = 0U )
        {
            Config.DebugConfig = { .SamplePeriod = std::numeric_limits<Float64>::min(), .DisplayLevel = InDisplayLevel };
            Bus.Advertise( Topics::Frame::Update, "Test" );
            Bus.Advertise( Topics::Renderer::FrameCompleted, "Test" );
            Bus.Advertise( Topics::Renderer::TechniqueChanged, "Test" );
            LUMEN_CHECK_HAS_VALUE( Module.OnStart() );
        }

        /** NOTE: A capture is written next to this test; nothing of it stays. */
        ~FDebugFixture () noexcept
        {
            Module.OnStop();
            for ( const FString &File : CaptureFiles )
            {
                static_cast<void>( Filesystem::FFile::Delete( Filesystem::FPath( File ) ) );
            }
        }

        void Tick () noexcept
        {
            HAL::FPlatformTime::Sleep( 0.001 );
            Bus.Publish( Topics::Frame::Update, Runtime::FBusFrameTick{} );
        }

        [[nodiscard]] FDebugStats GetStats ()
        {
            const auto Reply = Bus.Request( Topics::Debug::GetStats, FDebugStatsQuery{} );
            LUMEN_CHECK_HAS_VALUE( Reply );
            return *Reply;
        }

        [[nodiscard]] Script::TScriptResult<Script::FValue> GetStat ( const FStringView InName )
        {
            auto Reply = Bus.Request( Topics::Debug::GetStat, FString( InName ) );
            LUMEN_CHECK_HAS_VALUE( Reply );
            return std::move( *Reply );
        }

        [[nodiscard]] Script::FValue FindStats ( const FDebugStatsFilter &InFilter )
        {
            auto Reply = Bus.Request( Topics::Debug::FindStats, InFilter );
            LUMEN_CHECK_HAS_VALUE( Reply );
            return std::move( *Reply );
        }

        [[nodiscard]] Script::TScriptResult<FDebugDisplay> DisplayInfo ( const FDebugDisplay &InDisplay )
        {
            auto Reply = Bus.Request( Topics::Debug::DisplayInfo, InDisplay );
            LUMEN_CHECK_HAS_VALUE( Reply );
            return std::move( *Reply );
        }

        [[nodiscard]] Runtime::TRuntimeResult<void>
        SetStat ( const FStringView InCaller, const FStringView InName, const Script::FValue &InValue )
        {
            auto Reply = Bus.Request( Topics::Debug::SetStat, FDebugCustomStat{ .Name = FString( InName ), .Value = InValue },
                                      Runtime::FBusRequestContext{ .Caller = InCaller } );
            LUMEN_CHECK_HAS_VALUE( Reply );
            return std::move( *Reply );
        }

        [[nodiscard]] Script::TScriptResult<FString> StartCapture ( const FDebugCaptureRequest &InRequest )
        {
            auto Reply = Bus.Request( Topics::Debug::StartCapture, InRequest );
            LUMEN_CHECK_HAS_VALUE( Reply );
            if ( *Reply )
            {
                CaptureFiles.push_back( **Reply );
            }
            return std::move( *Reply );
        }

        [[nodiscard]] Script::TScriptResult<FDebugCaptureResult> StopCapture ()
        {
            auto Reply = Bus.Request( Topics::Debug::StopCapture, FDebugCaptureStop{} );
            LUMEN_CHECK_HAS_VALUE( Reply );
            return std::move( *Reply );
        }

        [[nodiscard]] Runtime::Internal::FDebugCaptureReport ReadReport ( const FString &InFile )
        {
            Runtime::Internal::FDebugCaptureReport Report;
            LUMEN_CHECK_HAS_VALUE( Parser::FromFile( Filesystem::FPath( InFile ), Report ) );
            return Report;
        }

        Runtime::FEngineBus Bus;
        Runtime::FEngineConfig Config;
        Runtime::FRuntimeLoopCounters Counters;
        TVector<FString> CaptureFiles;
        Runtime::FEngineDebugModule Module{ Bus, Config, Counters };
    };

    /* */

    /** @brief Blocks its first tick, keeps every sample, and leaves after a given number of them. */
    class FBlockingModule final : public Runtime::FEngineModule
    {
    public:

        struct FLog final
        {
            TOptional<FDebugStats> AtFirstTick;
            TVector<FDebugStats> Samples;
        };

        FBlockingModule ( Runtime::FEngineBus &InBus,
                          const Float64 InBlockSeconds,
                          const USize InSampleCount,
                          FLog &OutLog ) noexcept
            : FEngineModule( InBus, "Blocking" ), BlockSeconds( InBlockSeconds ), SampleCount( InSampleCount ), Log( OutLog )
        {
            /* */
        }

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override
        {
            Subscribe( Topics::Frame::Update, this, &FBlockingModule::OnUpdate );
            Subscribe( Topics::Debug::Sampled, this, &FBlockingModule::OnSampled );
            return {};
        }

    private:

        void OnUpdate ( const Runtime::FBusFrameTick & ) noexcept
        {
            if ( Log.AtFirstTick )
            {
                return;
            }
            const auto Stats = Request( Topics::Debug::GetStats, FDebugStatsQuery{} );
            Log.AtFirstTick.Emplace( Stats ? *Stats : FDebugStats{} );
            HAL::FPlatformTime::Sleep( BlockSeconds );
        }

        void OnSampled ( const FDebugStats &InStats ) noexcept
        {
            Log.Samples.push_back( InStats );
            if ( Log.Samples.size() >= SampleCount )
            {
                Send( Topics::Engine::ExitRequested, Runtime::FBusExitRequested{} );
            }
        }

        Float64 BlockSeconds = 0.0;
        USize SampleCount    = 0ULL;
        FLog &Log;
    };

    /* */

    [[nodiscard]] Runtime::FEngineConfig MakeHeadlessConfig ( const Float64 InSamplePeriod, const UInt32 InMaxFrameRate ) noexcept
    {
        Runtime::FEngineConfig Config;
        Config.RuntimeConfig.bHeadless      = true;
        Config.RenderingConfig.MaxFrameRate = InMaxFrameRate;
        Config.DebugConfig.SamplePeriod     = InSamplePeriod;
        return Config;
    }

    /* */

    [[nodiscard]] FBlockingModule::FLog
    RunEngine ( const Runtime::FEngineConfig &InConfig, const Float64 InBlockSeconds, const USize InSampleCount )
    {
        FBlockingModule::FLog Log;
        Runtime::FEngineRuntime Engine( InConfig );
        LUMEN_CHECK_HAS_VALUE(
            Engine.AddModule( MakeUnique<FBlockingModule>( Engine.GetBus(), InBlockSeconds, InSampleCount, Log ) ) );
        LUMEN_CHECK_HAS_VALUE( Engine.Run() );
        LUMEN_CHECK_EQ( Log.Samples.size(), InSampleCount );
        return Log;
    }

} // namespace

LUMEN_TEST( DebugService, GetStatAnswersAValueNothingOrAnError )
{
    FDebugFixture Fixture;
    Fixture.Tick();

    const auto Known = Fixture.GetStat( "Memory.ProcessBytes" );
    LUMEN_CHECK_HAS_VALUE( Known );
    LUMEN_CHECK_EQ( Known->Kind, Parser::EValueKind::Integer );
    LUMEN_CHECK_TRUE( Known->Magnitude > 0ULL );

    const auto Section = Fixture.GetStat( "Memory" );
    LUMEN_CHECK_HAS_VALUE( Section );
    LUMEN_CHECK_TRUE( Section->HasKey( "SystemTotalBytes" ) );

    const auto Absent = Fixture.GetStat( "Frame.FrameRate" );
    LUMEN_CHECK_HAS_VALUE( Absent );
    LUMEN_CHECK_EQ( Absent->Kind, Parser::EValueKind::Null );

    for ( const FStringView Unknown : { "Frame.Fps", "Fps", "Frame.", "" } )
    {
        const auto Refused = Fixture.GetStat( Unknown );
        LUMEN_CHECK_HAS_ERROR( Refused );
        LUMEN_CHECK_EQ( Refused.Error().Code, Script::EScriptErrorCode::UnknownName );
    }
}

LUMEN_TEST( DebugService, FindStatsFlattensTheNamesThatMatch )
{
    FDebugFixture Fixture;
    Fixture.Tick();

    const Script::FValue Memory = Fixture.FindStats( { .Names = { "Memory.*" } } );
    LUMEN_CHECK_EQ( Memory.Keys, ( TVector<FString>{ FString( "Memory.ProcessBytes" ), FString( "Memory.SystemTotalBytes" ),
                                                     FString( "Memory.VideoBytes" ), FString( "Memory.VideoTotalBytes" ) } ) );

    const Script::FValue Several = Fixture.FindStats( { .Names = { FString( "*Milliseconds" ), FString( "Content.Topics" ) } } );
    LUMEN_CHECK_TRUE( Several.HasKey( "Frame.TickMilliseconds" ) );
    LUMEN_CHECK_TRUE( Several.HasKey( "Load.MainThreadMilliseconds" ) );
    LUMEN_CHECK_TRUE( Several.HasKey( "Content.Topics" ) );
    LUMEN_CHECK_FALSE( Several.HasKey( "Content.Services" ) );

    const Script::FValue Everything = Fixture.FindStats( {} );
    LUMEN_CHECK_TRUE( Everything.HasKey( "Health.DroppedSnapshots" ) );
    LUMEN_CHECK_EQ( Everything.Find( "Frame.FrameRate" )->Kind, Parser::EValueKind::Null );

    LUMEN_CHECK_TRUE( Fixture.FindStats( { .Names = {} } ).Keys.empty() );
    LUMEN_CHECK_TRUE( Fixture.FindStats( { .Names = { "Nothing.*" } } ).Keys.empty() );
}

LUMEN_TEST( DebugService, AnAbsentProviderLeavesItsValuesEmpty )
{
    FDebugFixture Fixture;
    Fixture.Tick();
    Fixture.Tick();
    const FDebugStats Stats = Fixture.GetStats();

    LUMEN_CHECK_FALSE( Stats.Content.Worlds.HasValue() );
    LUMEN_CHECK_FALSE( Stats.Frame.Width.HasValue() );
    LUMEN_CHECK_TRUE( Stats.Content.Topics.HasValue() );
    LUMEN_CHECK_TRUE( Stats.Load.CpuPercent.HasValue() );
}

LUMEN_TEST( DebugService, FrameValuesFollowTheRenderSession )
{
    FDebugFixture Fixture;
    Fixture.Bus.Publish( Topics::Renderer::FrameCompleted,
                         FRenderFrameStatus{ .PresentCount = 10ULL, .Extent = { .Width = 640U, .Height = 360U } } );
    Fixture.Tick();
    HAL::FPlatformTime::Sleep( 0.02 );
    Fixture.Bus.Publish( Topics::Renderer::FrameCompleted,
                         FRenderFrameStatus{ .PresentCount = 12ULL, .Extent = { .Width = 640U, .Height = 360U } } );
    Fixture.Tick();

    const FDebugStats Open = Fixture.GetStats();
    LUMEN_CHECK_EQ( *Open.Frame.Width, 640U );
    LUMEN_CHECK_TRUE( *Open.Frame.FrameMilliseconds >= 10.0 );
    LUMEN_CHECK_TRUE( *Open.Frame.FrameRate <= 100.0 );

    Fixture.Bus.Publish( Topics::Renderer::TechniqueChanged, FRenderTechniqueState{ .bSessionOpen = false } );
    Fixture.Tick();

    const FDebugStats Closed = Fixture.GetStats();
    LUMEN_CHECK_FALSE( Closed.Frame.Width.HasValue() );
    LUMEN_CHECK_FALSE( Closed.Frame.FrameRate.HasValue() );
    LUMEN_CHECK_FALSE( Closed.Health.RejectedProxies.HasValue() );
}

LUMEN_TEST( DebugService, TheWorstImageIsKeptUntilTheNextSampleEvenBehindAFastOne )
{
    constexpr UInt64 Second = 1'000'000'000ULL;
    FDebugFixture Fixture;
    Fixture.Bus.Publish( Topics::Renderer::FrameCompleted, FRenderFrameStatus{ .PresentCount = 10ULL } );
    Fixture.Tick();

    /** Two images came since the last tick: the slow one is the one before the last. */
    Fixture.Bus.Publish( Topics::Renderer::FrameCompleted,
                         FRenderFrameStatus{ .PresentCount                       = 12ULL,
                                             .LastPresentIntervalNanoseconds     = Second,
                                             .PreviousPresentIntervalNanoseconds = 7ULL * Second } );
    Fixture.Tick();
    LUMEN_CHECK_EQ( *Fixture.GetStats().Frame.WorstFrameMilliseconds, 7000.0 );

    /** One image: the one before it was already counted. */
    Fixture.Bus.Publish( Topics::Renderer::FrameCompleted,
                         FRenderFrameStatus{ .PresentCount                       = 13ULL,
                                             .LastPresentIntervalNanoseconds     = 5ULL * Second,
                                             .PreviousPresentIntervalNanoseconds = 7ULL * Second } );
    Fixture.Tick();
    LUMEN_CHECK_EQ( *Fixture.GetStats().Frame.WorstFrameMilliseconds, 5000.0 );
}

LUMEN_TEST( DebugService, AFrameCapThatIsSetWhileRunningIsSeen )
{
    FDebugFixture Fixture;
    Fixture.Config.RenderingConfig.bVSync       = false;
    Fixture.Config.RenderingConfig.MaxFrameRate = 0U;

    /** Every work is measured and takes almost nothing. */
    UInt64 FrameCount        = 0ULL;
    const auto GetBottleneck = [&Fixture, &FrameCount]
    {
        ++FrameCount;
        Fixture.Counters.TickCount      = FrameCount;
        Fixture.Counters.ElapsedSeconds = static_cast<Float64>( FrameCount );
        Fixture.Bus.Publish( Topics::Renderer::FrameCompleted, FRenderFrameStatus{ .PresentCount       = FrameCount,
                                                                                   .RenderedFrameCount = FrameCount,
                                                                                   .GpuTimedFrameCount = FrameCount } );
        Fixture.Tick();
        return Fixture.GetStats().Load.Bottleneck;
    };
    LUMEN_CHECK_EQ( GetBottleneck(), EDebugBottleneck::Unknown );
    LUMEN_CHECK_EQ( GetBottleneck(), EDebugBottleneck::Unknown );

    Fixture.Config.RenderingConfig.MaxFrameRate = 30U;
    LUMEN_CHECK_EQ( GetBottleneck(), EDebugBottleneck::FrameCap );

    Fixture.Config.RenderingConfig.MaxFrameRate = 0U;
    LUMEN_CHECK_EQ( GetBottleneck(), EDebugBottleneck::Unknown );
    Fixture.Config.RenderingConfig.bVSync = true;
    LUMEN_CHECK_EQ( GetBottleneck(), EDebugBottleneck::FrameCap );
}

LUMEN_TEST( DebugService, EachSampleStartsANewWorstTick )
{
    FDebugFixture Fixture;
    Fixture.Tick();

    Fixture.Counters = {
        .TickCount = 1ULL, .ElapsedSeconds = 0.5, .BusySeconds = 0.5, .WorstTickSeconds = 0.5, .ModuleCount = 1ULL };
    Fixture.Tick();
    LUMEN_CHECK_EQ( *Fixture.GetStats().Frame.WorstTickMilliseconds, 500.0 );
    LUMEN_CHECK_EQ( Fixture.Counters.WorstTickSeconds, 0.0 );
}

LUMEN_TEST( DebugService, SubscribersWaitForTheFirstAverages )
{
    FDebugFixture Fixture;
    FSampleRecorder Recorder;
    const FSubscription Subscription =
        Fixture.Bus.Subscribe<&FSampleRecorder::Receive>( Topics::Debug::Sampled, &Recorder, "Test" );

    Fixture.Tick();
    LUMEN_CHECK_TRUE( Recorder.Samples.empty() );
    LUMEN_CHECK_TRUE( Fixture.GetStats().Memory.ProcessBytes.HasValue() );

    Fixture.Tick();
    LUMEN_CHECK_EQ( Recorder.Samples.size(), 1ULL );
    LUMEN_CHECK_TRUE( Recorder.Samples.front().Load.CpuPercent.HasValue() );
}

LUMEN_TEST( DebugService, DisplayInfoAppliesAndRetainsAValidLevel )
{
    FDebugFixture Fixture{ 2U };

    FDisplayRecorder Early;
    const FSubscription EarlySubscription =
        Fixture.Bus.Subscribe<&FDisplayRecorder::Receive>( Topics::Debug::DisplayChanged, &Early, "Test" );
    LUMEN_CHECK_EQ( Early.Displays.size(), 1ULL );
    LUMEN_CHECK_EQ( Early.Displays.front().Level, 2U );

    const auto Applied = Fixture.DisplayInfo( { .Level = MaxDebugDisplayLevel, .Names = { "Memory.*" } } );
    LUMEN_CHECK_HAS_VALUE( Applied );
    LUMEN_CHECK_EQ( Applied->Level, MaxDebugDisplayLevel );
    LUMEN_CHECK_EQ( Early.Displays.size(), 2ULL );

    const auto Refused = Fixture.DisplayInfo( { .Level = MaxDebugDisplayLevel + 1U, .Names = {} } );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_EQ( Refused.Error().Code, Script::EScriptErrorCode::InvalidArguments );
    LUMEN_CHECK_EQ( Early.Displays.size(), 2ULL );

    FDisplayRecorder Late;
    const FSubscription LateSubscription =
        Fixture.Bus.Subscribe<&FDisplayRecorder::Receive>( Topics::Debug::DisplayChanged, &Late, "Test" );
    LUMEN_CHECK_EQ( Late.Displays.size(), 1ULL );
    LUMEN_CHECK_EQ( Late.Displays.front().Level, MaxDebugDisplayLevel );
    LUMEN_CHECK_EQ( Late.Displays.front().Names.size(), 1ULL );
}

LUMEN_TEST( DebugService, AModulePublishesANumberUntilItLeaves )
{
    FDebugFixture Fixture;
    FSampleRecorder Recorder;
    const FSubscription Subscription =
        Fixture.Bus.Subscribe<&FSampleRecorder::Receive>( Topics::Debug::Sampled, &Recorder, "Test" );
    Fixture.Tick();

    /** Read at once by name, by pattern and by section, and part of the next sample. */
    LUMEN_CHECK_HAS_VALUE( Fixture.SetStat( "Mod.Boss", "Enemies", Script::ToValue( 12 ) ) );
    LUMEN_CHECK_EQ( Fixture.GetStat( "Custom.Mod.Boss.Enemies" )->Magnitude, 12ULL );
    LUMEN_CHECK_EQ( Fixture.FindStats( { .Names = { "Custom.*" } } ).Keys,
                    ( TVector<FString>{ FString( "Custom.Mod.Boss.Enemies" ) } ) );
    LUMEN_CHECK_TRUE( Fixture.GetStats().Custom.HasKey( "Mod" ) );
    Fixture.Tick();
    LUMEN_CHECK_TRUE( Recorder.Samples.back().Custom.HasKey( "Mod" ) );

    /** Nobody could release a number without an owner. */
    LUMEN_CHECK_HAS_ERROR( Fixture.SetStat( {}, "Enemies", Script::ToValue( 1 ) ) );

    Fixture.Bus.Send( Topics::Debug::UnregisterOwner, FServiceOwnerRelease{ .Owner = "Mod.Boss" } );
    const auto Gone = Fixture.GetStat( "Custom.Mod.Boss.Enemies" );
    LUMEN_CHECK_HAS_ERROR( Gone );
    LUMEN_CHECK_EQ( Gone.Error().Code, Script::EScriptErrorCode::UnknownName );
    Fixture.Tick();
    LUMEN_CHECK_TRUE( Recorder.Samples.back().Custom.Keys.empty() );
}

LUMEN_TEST( DebugService, ACaptureEndsByItselfAndAnotherCanFollow )
{
    FDebugFixture Fixture;
    FCaptureRecorder Recorder;
    const FSubscription Subscription =
        Fixture.Bus.Subscribe<&FCaptureRecorder::Receive>( Topics::Debug::CaptureFinished, &Recorder, "Test" );
    LUMEN_CHECK_HAS_VALUE( Fixture.SetStat( "Game", "Enemies", Script::ToValue( 12 ) ) );

    const FDebugCaptureRequest Request{ .Name    = "Boss",
                                        .Seconds = 0.02,
                                        .Period  = TOptional<Float64>( 0.002 ),
                                        .Names   = { "Custom.*", "Frame.FrameRate", "Memory.ProcessBytes" } };
    const auto File = Fixture.StartCapture( Request );
    LUMEN_CHECK_HAS_VALUE( File );
    LUMEN_CHECK_TRUE( File->ends_with( "Captures/Boss.json" ) );

    const auto Second = Fixture.StartCapture( { .Name = "Other" } );
    LUMEN_CHECK_HAS_ERROR( Second );
    LUMEN_CHECK_EQ( Second.Error().Code, Script::EScriptErrorCode::Rejected );
    LUMEN_CHECK_TRUE( Second.Error().Message.find( "Boss" ) != FString::npos );

    for ( UInt32 TickIndex = 0U; TickIndex < 200U and Recorder.Results.empty(); ++TickIndex )
    {
        Fixture.Tick();
    }
    LUMEN_CHECK_EQ( Recorder.Results.size(), 1ULL );
    const FDebugCaptureResult &Result = Recorder.Results.front();
    LUMEN_CHECK_EQ( *Result.File, *File );
    LUMEN_CHECK_TRUE( Result.SampleCount >= 1ULL and Result.SampleCount <= 11ULL );

    const Runtime::Internal::FDebugCaptureReport Report = Fixture.ReadReport( *File );
    LUMEN_CHECK_EQ( Report.Seconds.size(), Result.SampleCount );
    LUMEN_CHECK_TRUE( Report.Seconds.front() >= 0.002 and Report.Seconds.back() >= 0.02 );
    LUMEN_CHECK_EQ( Report.Series.Keys.size(), 3ULL );
    LUMEN_CHECK_EQ( Report.Series.Find( "Custom.Game.Enemies" )->Items.size(), Result.SampleCount );
    LUMEN_CHECK_EQ( Report.Series.Find( "Frame.FrameRate" )->Items.front().Kind, Parser::EValueKind::Null );
    LUMEN_CHECK_EQ( Report.Summary.Keys,
                    ( TVector<FString>{ FString( "Memory.ProcessBytes" ), FString( "Custom.Game.Enemies" ) } ) );

    LUMEN_CHECK_HAS_ERROR( Fixture.StopCapture() );
    LUMEN_CHECK_HAS_VALUE( Fixture.StartCapture( Request ) );
}

LUMEN_TEST( DebugService, ACaptureThatWouldRecordNothingIsRefused )
{
    FDebugFixture Fixture;
    const auto Refused =
        Fixture.StartCapture( { .Name = "Boss", .Seconds = 1.0, .Period = TOptional<Float64>( 0.1 ), .Names = { "Fram.*" } } );
    LUMEN_CHECK_HAS_ERROR( Refused );
    LUMEN_CHECK_EQ( Refused.Error().Code, Script::EScriptErrorCode::UnknownName );
    LUMEN_CHECK_TRUE( Refused.Error().Message.find( "Fram.*" ) != FString::npos );
    LUMEN_CHECK_HAS_ERROR( Fixture.StopCapture() );
}

LUMEN_TEST( DebugService, TheEngineStoppingEndsTheCapture )
{
    FDebugFixture Fixture;
    const auto File = Fixture.StartCapture(
        { .Name = "Session", .Seconds = 600.0, .Period = TOptional<Float64>( 0.1 ), .Names = { "Content.Topics" } } );
    LUMEN_CHECK_HAS_VALUE( File );
    Fixture.Tick();
    HAL::FPlatformTime::Sleep( 0.1 );
    Fixture.Tick();

    Fixture.Module.OnStop();
    LUMEN_CHECK_EQ( Fixture.ReadReport( *File ).Seconds.size(), 1ULL );
}

LUMEN_TEST( DebugService, ACaptureHasItsOwnPaceAndItsOwnWorstTick )
{
    FDebugFixture Fixture;
    Fixture.Tick();
    LUMEN_CHECK_HAS_VALUE( Fixture.StartCapture(
        { .Name = "Slow", .Seconds = 600.0, .Period = TOptional<Float64>( 0.1 ), .Names = { "Frame.WorstTickMilliseconds" } } ) );
    Fixture.Tick();

    /** The service takes a sample at each tick, the capture only one at the end: both see the worst tick of theirs. */
    const auto TickAfter = [&Fixture] ( const Float64 InSeconds )
    {
        ++Fixture.Counters.TickCount;
        Fixture.Counters.ElapsedSeconds += InSeconds;
        Fixture.Counters.WorstTickSeconds = InSeconds;
        Fixture.Tick();
        return *Fixture.GetStats().Frame.WorstTickMilliseconds;
    };
    LUMEN_CHECK_EQ( TickAfter( 0.5 ), 500.0 );
    LUMEN_CHECK_EQ( TickAfter( 0.25 ), 250.0 );
    HAL::FPlatformTime::Sleep( 0.1 );
    LUMEN_CHECK_EQ( TickAfter( 0.125 ), 125.0 );

    const auto Result = Fixture.StopCapture();
    LUMEN_CHECK_HAS_VALUE( Result );
    LUMEN_CHECK_EQ( Result->SampleCount, 1ULL );
    LUMEN_CHECK_EQ( Parser::WriteJSON( Fixture.ReadReport( *Result->File ).Series, { .bPretty = false } ),
                    FString( R"({"Frame.WorstTickMilliseconds":[500]})" ) );
}

LUMEN_TEST( DebugService, AWrongConfigurationStopsTheStart )
{
    for ( const Float64 Period :
          { 0.0, -1.0, std::numeric_limits<Float64>::infinity(), std::numeric_limits<Float64>::quiet_NaN() } )
    {
        Runtime::FEngineRuntime Engine( MakeHeadlessConfig( Period, 0U ) );
        const auto Started = Engine.Start();
        LUMEN_CHECK_HAS_ERROR( Started );
        LUMEN_CHECK_TRUE( Started.Error().Message.find( "SamplePeriod" ) != FString::npos );
    }

    Runtime::FEngineConfig Config   = MakeHeadlessConfig( 0.25, 0U );
    Config.DebugConfig.DisplayLevel = MaxDebugDisplayLevel + 1U;
    Runtime::FEngineRuntime Engine( Config );
    LUMEN_CHECK_HAS_ERROR( Engine.Start() );
}

LUMEN_TEST( DebugService, ABlockedTickShowsInFullInAHeadlessEngine )
{
    /**
     * INFO: 200 ms is three times MaxFrameTime: the old statistic, made from the capped delta, showed 67 ms.
     */
    const FBlockingModule::FLog Log = RunEngine( MakeHeadlessConfig( 0.05, 0U ), 0.2, 2ULL );

    LUMEN_CHECK_TRUE( Log.AtFirstTick->Memory.ProcessBytes.HasValue() );
    LUMEN_CHECK_FALSE( Log.AtFirstTick->Frame.TickRate.HasValue() );

    const FDebugStats &Blocked = Log.Samples.front();
    LUMEN_CHECK_TRUE( *Blocked.Frame.WorstTickMilliseconds >= 200.0 );
    LUMEN_CHECK_TRUE( *Blocked.Load.MainThreadMilliseconds >= 200.0 );
    LUMEN_CHECK_EQ( *Blocked.Content.Worlds, 0ULL );
    LUMEN_CHECK_TRUE( *Blocked.Content.Modules >= 7ULL );
    LUMEN_CHECK_FALSE( Blocked.Frame.FrameRate.HasValue() );
    LUMEN_CHECK_FALSE( Blocked.Frame.Width.HasValue() );

    LUMEN_CHECK_TRUE( *Log.Samples.back().Frame.WorstTickMilliseconds < *Blocked.Frame.WorstTickMilliseconds );
}

} // namespace Lumen

/**
 * @file EngineDebugModule.cpp
 * @brief Debug provider: samples the engine counters and answers by section, by name or by event; records captures.
 */

#include <Engine/Modules/EngineDebugModule.hpp>

#include <Algo/Any.hpp>
#include <Errors/RuntimeErrorConversion.hpp>
#include <Filesystem/Path.hpp>
#include <HAL/PlatformTime.hpp>
#include <Parser/ParserPath.hpp>
#include <Script/ScriptMarshal.hpp>
#include <String/StringUtils.hpp>
#include <Thread/Thread.hpp>

#include <cmath>
#include <format>
#include <utility>

/**
 * Private
 */

namespace
{

constexpr Lumen::Float64 NanosecondsPerSecond = 1.0e9;

/** @brief Next to the executable. */
constexpr Lumen::FStringView CaptureDirectory = "Captures";

/* */

Lumen::Script::TScriptResult<void> ValidateDisplay ( const Lumen::FDebugDisplay &InDisplay ) noexcept
{
    if ( InDisplay.Level > Lumen::MaxDebugDisplayLevel ) [[unlikely]]
    {
        return Lumen::Script::MakeScriptFailure(
            Lumen::Script::EScriptErrorCode::InvalidArguments,
            std::format( "The debug display level goes from 0 to {} (got {}).", Lumen::MaxDebugDisplayLevel, InDisplay.Level ) );
    }
    return {};
}

/* */

/** @brief Appends to OutFound every value under InNode whose dotted path matches one of InPatterns. */
void CollectStats /**< NOLINT(misc-no-recursion) */ ( const Lumen::Script::FValue &InNode,
                                                      const Lumen::FString &InPath,
                                                      const Lumen::TVector<Lumen::FString> &InPatterns,
                                                      Lumen::Script::FValue &OutFound ) noexcept
{
    if ( InNode.Kind == Lumen::Parser::EValueKind::Object )
    {
        for ( Lumen::USize Index = 0ULL; Index < InNode.Items.size(); ++Index )
        {
            Lumen::FString Path = InPath;
            Lumen::AppendSeparated( Path, InNode.Keys[Index], "." );
            CollectStats( InNode.Items[Index], Path, InPatterns, OutFound );
        }
        return;
    }

    const Lumen::Bool bMatches =
        Lumen::Algo::AnyOf( InPatterns, [&InPath] ( const Lumen::FString &InPattern ) noexcept -> Lumen::Bool
    {
        return Lumen::MatchesWildcard( InPattern, InPath );
    } );
    if ( bMatches )
    {
        OutFound.Append( InPath, InNode );
    }
}

/* */

Lumen::Script::FValue FindStats ( const Lumen::FDebugStats &InStats, const Lumen::TVector<Lumen::FString> &InPatterns ) noexcept
{
    Lumen::Script::FValue Found = Lumen::Script::FValue::MakeObject();
    CollectStats( Lumen::Script::ToValue( InStats ), {}, InPatterns, Found );
    return Found;
}

} // namespace

/**
 * Public
 */

Lumen::Runtime::FEngineDebugModule::FEngineDebugModule ( FEngineBus &InBus,
                                                         const FEngineConfig &InConfig,
                                                         FRuntimeLoopCounters &InOutCounters ) noexcept
    : FEngineModule( InBus, "Debug" ), Config( InConfig ), Counters( InOutCounters )
{
    /* */
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineDebugModule::OnStartImpl () noexcept
{
    const FDebugConfig &DebugConfig = Config.DebugConfig;
    if ( not std::isfinite( DebugConfig.SamplePeriod ) or DebugConfig.SamplePeriod <= 0.0 ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidDesc,
                               std::format( "DebugConfig.SamplePeriod must be a positive, finite number of seconds (got {}).",
                                            DebugConfig.SamplePeriod ) );
    }
    const FDebugDisplay Display{ .Level = DebugConfig.DisplayLevel, .Names = {} };
    LUMEN_TRY( ValidateDisplay( Display ) );

    Respond( Topics::Debug::GetStats, this, &FEngineDebugModule::OnGetStats );
    Respond( Topics::Debug::GetStat, this, &FEngineDebugModule::OnGetStat );
    Respond( Topics::Debug::FindStats, this, &FEngineDebugModule::OnFindStats );
    Respond( Topics::Debug::DisplayInfo, this, &FEngineDebugModule::OnDisplayInfo );
    Respond( Topics::Debug::SetStat, this, &FEngineDebugModule::OnSetStat );
    Respond( Topics::Debug::StartCapture, this, &FEngineDebugModule::OnStartCapture );
    Respond( Topics::Debug::StopCapture, this, &FEngineDebugModule::OnStopCapture );
    Advertise( Topics::Debug::Sampled );
    Advertise( Topics::Debug::DisplayChanged, Display );
    Advertise( Topics::Debug::CaptureFinished );
    Advertise( Topics::Debug::UnregisterOwner );
    Subscribe( Topics::Debug::UnregisterOwner, this, &FEngineDebugModule::OnUnregisterOwner );
    Subscribe( Topics::Frame::Update, this, &FEngineDebugModule::OnFrameUpdate, EBusTopicNeed::Optional );
    Subscribe( Topics::Renderer::FrameCompleted, this, &FEngineDebugModule::OnFrameCompleted, EBusTopicNeed::Optional );
    Subscribe( Topics::Renderer::TechniqueChanged, this, &FEngineDebugModule::OnTechniqueChanged, EBusTopicNeed::Optional );
    return {};
}

/* */

void Lumen::Runtime::FEngineDebugModule::OnStopImpl () noexcept
{
    if ( Running )
    {
        FinishCapture();
    }
}

/**
 * Private
 */

Lumen::FDebugStats Lumen::Runtime::FEngineDebugModule::OnGetStats ( const FBusRequestContext & /** InContext */,
                                                                    const FDebugStatsQuery & /** InQuery */ ) noexcept
{
    return ReadStats();
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
Lumen::Runtime::FEngineDebugModule::OnGetStat ( const FBusRequestContext & /** InContext */, const FString &InName ) noexcept
{
    const Script::FValue Document     = Script::ToValue( ReadStats() );
    const Script::FValue *const Found = Parser::FindPath( Document, InName );
    if ( Found == nullptr )
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::UnknownName,
                                          std::format( "No debug statistic is named '{}'.", InName ) );
    }
    return *Found;
}

/* */

Lumen::Script::FValue Lumen::Runtime::FEngineDebugModule::OnFindStats ( const FBusRequestContext & /** InContext */,
                                                                        const FDebugStatsFilter &InFilter ) noexcept
{
    return FindStats( ReadStats(), InFilter.Names );
}

/* */

Lumen::Script::TScriptResult<Lumen::FDebugDisplay>
Lumen::Runtime::FEngineDebugModule::OnDisplayInfo ( const FBusRequestContext & /** InContext */,
                                                    const FDebugDisplay &InDisplay ) noexcept
{
    LUMEN_TRY( ValidateDisplay( InDisplay ) );
    Publish( Topics::Debug::DisplayChanged, InDisplay );
    return InDisplay;
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineDebugModule::OnSetStat ( const FBusRequestContext &InContext,
                                                                                     const FDebugCustomStat &InStat ) noexcept
{
    LUMEN_EXPECT( Owner, RequireServiceOwner( InContext, Topics::Debug::SetStat.Name ) );
    return CustomStats.Set( Owner, InStat );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Runtime::FEngineDebugModule::OnStartCapture ( const FBusRequestContext & /** InContext */,
                                                     const FDebugCaptureRequest &InRequest ) noexcept
{
    if ( Running ) [[unlikely]]
    {
        return Script::MakeScriptFailure(
            Script::EScriptErrorCode::Rejected,
            std::format( "The capture '{}' is still running: stop it first.", Running->Capture.GetName() ) );
    }
    if ( FindStats( ReadStats(), InRequest.Names ).Keys.empty() ) [[unlikely]]
    {
        return Script::MakeScriptFailure(
            Script::EScriptErrorCode::UnknownName,
            std::format( "No debug statistic matches '{}'.", JoinStrings( InRequest.Names, ", " ) ) );
    }
    LUMEN_OPTIONAL_AS( Directory, Filesystem::GetExecutableDirectory(),
                       ( Script::FScriptError{ .Code    = Script::EScriptErrorCode::Unavailable,
                                               .Message = "The directory of the executable is unknown." } ) );
    LUMEN_EXPECT( Capture,
                  Internal::FDebugCapture::Start( InRequest, Config.DebugConfig.SamplePeriod, Directory / CaptureDirectory ) );
    Running.Emplace( FRunningCapture{ .Capture = std::move( Capture ), .Reader = {}, .StartSeconds = 0.0 } );
    return Running->Capture.GetFile();
}

/* */

Lumen::Script::TScriptResult<Lumen::FDebugCaptureResult>
Lumen::Runtime::FEngineDebugModule::OnStopCapture ( const FBusRequestContext & /** InContext */,
                                                    const FDebugCaptureStop & /** InStop */ ) noexcept
{
    if ( not Running ) [[unlikely]]
    {
        return Script::MakeScriptFailure( Script::EScriptErrorCode::Rejected, "No capture is running." );
    }
    return FinishCapture();
}

/* */

void Lumen::Runtime::FEngineDebugModule::OnUnregisterOwner ( const FServiceOwnerRelease &InRelease ) noexcept
{
    CustomStats.ReleaseOwner( InRelease.Owner );
}

/* */

void Lumen::Runtime::FEngineDebugModule::OnFrameUpdate ( const FBusFrameTick & /** InTick */ ) noexcept
{
    KeepWorst( std::exchange( Counters.WorstTickSeconds, 0.0 ), 0ULL );

    const Float64 NowSeconds = HAL::FPlatformTime::Seconds();
    if ( Service.IsDue( NowSeconds, Config.DebugConfig.SamplePeriod ) ) [[unlikely]]
    {
        SampleService( NowSeconds );
    }
    if ( Running and Running->Reader.IsDue( NowSeconds, Running->Capture.GetPeriod() ) ) [[unlikely]]
    {
        SampleCapture( NowSeconds );
    }
}

/* */

void Lumen::Runtime::FEngineDebugModule::OnFrameCompleted ( const FRenderFrameStatus &InStatus ) noexcept
{
    if ( not RenderStatus or RenderStatus->PresentCount != InStatus.PresentCount )
    {
        PresentSeconds = HAL::FPlatformTime::Seconds();
        KeepWorst( 0.0, InStatus.LastPresentIntervalNanoseconds );
    }
    if ( RenderStatus and InStatus.PresentCount > RenderStatus->PresentCount + 1ULL )
    {
        KeepWorst( 0.0, InStatus.PreviousPresentIntervalNanoseconds );
    }
    RenderStatus.Emplace( InStatus );
}

/* */

void Lumen::Runtime::FEngineDebugModule::OnTechniqueChanged ( const FRenderTechniqueState &InState ) noexcept
{
    if ( not InState.bSessionOpen )
    {
        RenderStatus.Reset();
        Service.WorstPresentNanoseconds = 0ULL;
        if ( Running )
        {
            Running->Reader.WorstPresentNanoseconds = 0ULL;
        }
    }
}

/* */

void Lumen::Runtime::FEngineDebugModule::KeepWorst ( const Float64 InTickSeconds, const UInt64 InPresentNanoseconds ) noexcept
{
    Service.KeepWorst( InTickSeconds, InPresentNanoseconds );
    if ( Running )
    {
        Running->Reader.KeepWorst( InTickSeconds, InPresentNanoseconds );
    }
}

/* */

void Lumen::Runtime::FEngineDebugModule::SampleService ( const Float64 InSeconds ) noexcept
{
    const Bool bFirst = not Service.LastSample.HasValue();
    Stats             = TakeStats( Service, InSeconds );

    /**
     * INFO: The first sample only starts the first period: requests see its totals, subscribers wait for averages.
     */
    if ( not bFirst )
    {
        Publish( Topics::Debug::Sampled, Stats );
    }
}

/* */

void Lumen::Runtime::FEngineDebugModule::SampleCapture ( const Float64 InSeconds ) noexcept
{
    const Bool bFirst       = not Running->Reader.LastSample.HasValue();
    const FDebugStats Taken = TakeStats( Running->Reader, InSeconds );

    /**
     * INFO: Taken on the frame after the request, so that the capture does not measure its own start.
     */
    if ( bFirst )
    {
        Running->StartSeconds = InSeconds;
        return;
    }
    Running->Capture.Append( InSeconds - Running->StartSeconds, FindStats( Taken, Running->Capture.GetPatterns() ) );
    if ( Running->Capture.IsOver() )
    {
        FinishCapture();
    }
}

/* */

Lumen::FDebugCaptureResult Lumen::Runtime::FEngineDebugModule::FinishCapture () noexcept
{
    /**
     * INFO: Over before it is announced, so that a subscriber can start the next one.
     */
    const FDebugCaptureResult Result = Running->Capture.Finish();
    Running.Reset();
    Publish( Topics::Debug::CaptureFinished, Result );
    return Result;
}

/* */

Lumen::FDebugStats Lumen::Runtime::FEngineDebugModule::ReadStats () noexcept
{
    FDebugStats Current = Stats;
    Current.Custom      = CustomStats.MakeDocument();
    return Current;
}

/* */

Lumen::FDebugStats Lumen::Runtime::FEngineDebugModule::TakeStats ( Internal::FDebugReader &InOutReader,
                                                                   const Float64 InSeconds ) noexcept
{
    const Internal::FDebugSample Sample = TakeSample( InOutReader, InSeconds );
    FDebugStats Taken                   = Internal::MakeDebugStats( InOutReader.LastSample, Sample );
    Taken.Custom                        = CustomStats.MakeDocument();
    InOutReader                         = Internal::FDebugReader{ .LastSample = TOptional<Internal::FDebugSample>( Sample ) };
    return Taken;
}

/* */

Lumen::Runtime::Internal::FDebugSample Lumen::Runtime::FEngineDebugModule::TakeSample ( const Internal::FDebugReader &InReader,
                                                                                        const Float64 InSeconds ) noexcept
{
    Internal::FDebugSample Sample{
        .Seconds             = InSeconds,
        .LogicalCoreCount    = FThread::HardwareConcurrency(),
        .Loop                = Counters,
        .Bus                 = Bus->GetStatistics(),
        .Resources           = HAL::FPlatformResources::Sample(),
        .Worlds              = {},
        .Render              = RenderStatus,
        .PresentSeconds      = PresentSeconds,
        .WorstPresentSeconds = static_cast<Float64>( InReader.WorstPresentNanoseconds ) / NanosecondsPerSecond,
        .bFrameCapped        = Config.RenderingConfig.bVSync or Config.RenderingConfig.MaxFrameRate > 0U,
    };
    if ( const auto Worlds = Request( Topics::World::GetStatistics, FWorldStatisticsQuery{} ) )
    {
        Sample.Worlds.Emplace( *Worlds );
    }
    Sample.Loop.WorstTickSeconds = InReader.WorstTickSeconds;
    return Sample;
}

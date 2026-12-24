/**
 * @file EngineDebugModule.cpp
 * @brief Debug provider: samples the engine counters and answers by section, by name or by event.
 */

#include <Engine/Modules/EngineDebugModule.hpp>

#include <Algo/Any.hpp>
#include <Errors/RuntimeErrorConversion.hpp>
#include <HAL/PlatformTime.hpp>
#include <Maths/Scalar.hpp>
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
    Advertise( Topics::Debug::Sampled );
    Advertise( Topics::Debug::DisplayChanged, Display );
    Subscribe( Topics::Frame::Update, this, &FEngineDebugModule::OnFrameUpdate, EBusTopicNeed::Optional );
    Subscribe( Topics::Renderer::FrameCompleted, this, &FEngineDebugModule::OnFrameCompleted, EBusTopicNeed::Optional );
    Subscribe( Topics::Renderer::TechniqueChanged, this, &FEngineDebugModule::OnTechniqueChanged, EBusTopicNeed::Optional );
    return {};
}

/**
 * Private
 */

Lumen::FDebugStats Lumen::Runtime::FEngineDebugModule::OnGetStats ( const FBusRequestContext & /** InContext */,
                                                                    const FDebugStatsQuery & /** InQuery */ ) noexcept
{
    return Stats;
}

/* */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
Lumen::Runtime::FEngineDebugModule::OnGetStat ( const FBusRequestContext & /** InContext */, const FString &InName ) noexcept
{
    const Script::FValue Document     = Script::ToValue( Stats );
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
    Script::FValue Found = Script::FValue::MakeObject();
    CollectStats( Script::ToValue( Stats ), {}, InFilter.Names, Found );
    return Found;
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

void Lumen::Runtime::FEngineDebugModule::OnFrameUpdate ( const FBusFrameTick & /** InTick */ ) noexcept
{
    const Float64 NowSeconds = HAL::FPlatformTime::Seconds();
    if ( LastSample and NowSeconds - LastSample->Seconds < Config.DebugConfig.SamplePeriod ) [[likely]]
    {
        return;
    }

    const Bool bFirst                   = not LastSample.HasValue();
    const Internal::FDebugSample Sample = TakeSample( NowSeconds );
    Stats                               = Internal::MakeDebugStats( LastSample, Sample );
    LastSample                          = TOptional<Internal::FDebugSample>( Sample );

    /**
     * INFO: The first sample only starts the first period: requests see its totals, subscribers wait for averages.
     */
    if ( not bFirst )
    {
        Publish( Topics::Debug::Sampled, Stats );
    }
}

/* */

void Lumen::Runtime::FEngineDebugModule::OnFrameCompleted ( const FRenderFrameStatus &InStatus ) noexcept
{
    if ( not RenderStatus or RenderStatus->PresentCount != InStatus.PresentCount )
    {
        PresentSeconds          = HAL::FPlatformTime::Seconds();
        WorstPresentNanoseconds = Maths::Max( WorstPresentNanoseconds, InStatus.LastPresentIntervalNanoseconds );
    }
    if ( RenderStatus and InStatus.PresentCount > RenderStatus->PresentCount + 1ULL )
    {
        WorstPresentNanoseconds = Maths::Max( WorstPresentNanoseconds, InStatus.PreviousPresentIntervalNanoseconds );
    }
    RenderStatus.Emplace( InStatus );
}

/* */

void Lumen::Runtime::FEngineDebugModule::OnTechniqueChanged ( const FRenderTechniqueState &InState ) noexcept
{
    if ( not InState.bSessionOpen )
    {
        RenderStatus.Reset();
        WorstPresentNanoseconds = 0ULL;
    }
}

/* */

Lumen::Runtime::Internal::FDebugSample Lumen::Runtime::FEngineDebugModule::TakeSample ( const Float64 InSeconds ) noexcept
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
        .WorstPresentSeconds = static_cast<Float64>( WorstPresentNanoseconds ) / NanosecondsPerSecond,
        .bFrameCapped        = Config.RenderingConfig.bVSync or Config.RenderingConfig.MaxFrameRate > 0U,
    };
    if ( const auto Worlds = Request( Topics::World::GetStatistics, FWorldStatisticsQuery{} ) )
    {
        Sample.Worlds.Emplace( *Worlds );
    }
    Counters.WorstTickSeconds = 0.0;
    WorstPresentNanoseconds   = 0ULL;
    return Sample;
}

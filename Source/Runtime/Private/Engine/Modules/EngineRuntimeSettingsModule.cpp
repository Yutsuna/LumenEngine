/**
 * @file EngineRuntimeSettingsModule.cpp
 * @brief Live runtime loop settings and statistics service.
 */

#include <Engine/Modules/EngineRuntimeSettingsModule.hpp>

#include <cmath>
#include <format>

/**
 * Private
 */

namespace
{

constexpr Lumen::Float64 AverageFrameWeight = 0.1;

} // namespace

/**
 * Public
 */

Lumen::Runtime::FEngineRuntimeSettingsModule::FEngineRuntimeSettingsModule ( FEngineBus &InBus,
                                                                             UInt32 &InOutMaxFrameRate,
                                                                             Float64 &InOutMaxFrameTime ) noexcept
    : FEngineModule( InBus, "RuntimeSettings" ), MaxFrameRate( InOutMaxFrameRate ), MaxFrameTime( InOutMaxFrameTime )
{
    /* */
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineRuntimeSettingsModule::OnStartImpl () noexcept
{
    Respond( Topics::Runtime::GetLoopSettings, this, &FEngineRuntimeSettingsModule::OnGetLoopSettings );
    Respond( Topics::Runtime::SetLoopSettings, this, &FEngineRuntimeSettingsModule::OnSetLoopSettings );
    Respond( Topics::Runtime::GetStatistics, this, &FEngineRuntimeSettingsModule::OnGetStatistics );
    Subscribe( Topics::Frame::Update, this, &FEngineRuntimeSettingsModule::OnFrameUpdate, EBusTopicNeed::Optional );
    Subscribe( Topics::Renderer::FrameCompleted, this, &FEngineRuntimeSettingsModule::OnFrameCompleted, EBusTopicNeed::Optional );
    return {};
}

/**
 * Private
 */

Lumen::Runtime::FRuntimeLoopSettings
Lumen::Runtime::FEngineRuntimeSettingsModule::OnGetLoopSettings ( const FBusRequestContext & /** InContext */,
                                                                  const FRuntimeServiceQuery & /** InQuery */ ) noexcept
{
    return FRuntimeLoopSettings{ .MaxFrameRate = MaxFrameRate, .MaxFrameTime = MaxFrameTime };
}

/* */

Lumen::Runtime::FRuntimeLoopSettingsResult
Lumen::Runtime::FEngineRuntimeSettingsModule::OnSetLoopSettings ( const FBusRequestContext & /** InContext */,
                                                                  const FRuntimeLoopSettings &InSettings ) noexcept
{
    if ( not std::isfinite( InSettings.MaxFrameTime ) or InSettings.MaxFrameTime <= 0.0 ) [[unlikely]]
    {
        return Script::MakeScriptFailure(
            Script::EScriptErrorCode::InvalidArguments,
            std::format( "MaxFrameTime must be a positive, finite number of seconds (got {}).", InSettings.MaxFrameTime ) );
    }

    MaxFrameRate = InSettings.MaxFrameRate;
    MaxFrameTime = InSettings.MaxFrameTime;
    return InSettings;
}

/* */

Lumen::Runtime::FRuntimeStat
Lumen::Runtime::FEngineRuntimeSettingsModule::OnGetStatistics ( const FBusRequestContext & /** InContext */,
                                                                const FRuntimeServiceQuery & /** InQuery */ ) noexcept
{
    return Stat;
}

/* */

void Lumen::Runtime::FEngineRuntimeSettingsModule::OnFrameUpdate ( const FBusFrameTick &InTick ) noexcept
{
    const Float64 Milliseconds = InTick.DeltaSeconds * 1000.0;

    ++Stat.FrameCount;
    Stat.FrameMilliseconds = Milliseconds;
    Stat.AverageFrameMilliseconds =
        Stat.FrameCount == 1ULL
            ? Milliseconds
            : Stat.AverageFrameMilliseconds + ( Milliseconds - Stat.AverageFrameMilliseconds ) * AverageFrameWeight;
}

/* */

void Lumen::Runtime::FEngineRuntimeSettingsModule::OnFrameCompleted ( const FRenderFrameStatus &InStatus ) noexcept
{
    Stat.bHasRenderer = true;
    Stat.Renderer     = InStatus;
}

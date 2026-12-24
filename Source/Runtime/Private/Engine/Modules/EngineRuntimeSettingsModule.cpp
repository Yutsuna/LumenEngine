/**
 * @file EngineRuntimeSettingsModule.cpp
 * @brief Live runtime loop settings service.
 */

#include <Engine/Modules/EngineRuntimeSettingsModule.hpp>

#include <cmath>
#include <format>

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

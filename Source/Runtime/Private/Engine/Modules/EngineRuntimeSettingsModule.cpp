/**
 * @file EngineRuntimeSettingsModule.cpp
 * @brief Console surface of the Runtime itself: live loop settings, quit and frame statistics.
 */

#include <Engine/Modules/EngineRuntimeSettingsModule.hpp>

#include <Parser/ParserJSON.hpp>

#include <Services/RendererService.hpp>

#include <cmath>
#include <format>

/**
 * Private
 */

namespace
{

/** @brief Weight of the newest frame in the average: about the last twenty frames count. */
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
    Subscribe( Topics::Frame::Update, this, &FEngineRuntimeSettingsModule::OnFrameUpdate, EBusTopicNeed::Optional );
    Subscribe( Topics::Renderer::FrameCompleted, this, &FEngineRuntimeSettingsModule::OnFrameCompleted, EBusTopicNeed::Optional );

    FConsoleRegistrar Console{ GetProviderScope() };
    LUMEN_TRY( Console.Variable( "RenderingConfig.MaxFrameRate", "Frames per second the loop is paced to; 0 is uncapped.", this,
                                 &FEngineRuntimeSettingsModule::GetMaxFrameRate,
                                 &FEngineRuntimeSettingsModule::SetMaxFrameRate ) );
    LUMEN_TRY( Console.Variable( "RuntimeConfig.MaxFrameTime", "Longest frame duration, in seconds, the simulation is fed.", this,
                                 &FEngineRuntimeSettingsModule::GetMaxFrameTime,
                                 &FEngineRuntimeSettingsModule::SetMaxFrameTime ) );
    LUMEN_TRY( Console.Command( "quit", "Ends the run at the end of this frame.", this, &FEngineRuntimeSettingsModule::OnQuit ) );
    LUMEN_TRY( Console.Command( "stat", "Prints frame timings and the latest renderer frame status.", this,
                                &FEngineRuntimeSettingsModule::OnStat ) );
    return {};
}

/**
 * Private
 */

Lumen::UInt32 Lumen::Runtime::FEngineRuntimeSettingsModule::GetMaxFrameRate () const noexcept
{
    return MaxFrameRate;
}

/* */

Lumen::Script::TScriptResult<void>
Lumen::Runtime::FEngineRuntimeSettingsModule::SetMaxFrameRate ( const UInt32 &InValue ) noexcept
{
    MaxFrameRate = InValue;
    return {};
}

/* */

Lumen::Float64 Lumen::Runtime::FEngineRuntimeSettingsModule::GetMaxFrameTime () const noexcept
{
    return MaxFrameTime;
}

/* */

Lumen::Script::TScriptResult<void>
Lumen::Runtime::FEngineRuntimeSettingsModule::SetMaxFrameTime ( const Float64 &InValue ) noexcept
{
    /**
     * INFO: The same rule Start applies to the configuration: the loop divides by neither, but a
     *       non-positive clamp would freeze the simulation clock.
     */
    if ( not std::isfinite( InValue ) or InValue <= 0.0 ) [[unlikely]]
    {
        return MakeUnexpected( Script::FScriptError{ .Code    = Script::EScriptErrorCode::InvalidArguments,
                                                     .Message = std::format( "RuntimeConfig.MaxFrameTime must be a positive, "
                                                                             "finite number of seconds (got {}).",
                                                                             InValue ) } );
    }
    MaxFrameTime = InValue;
    return {};
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Runtime::FEngineRuntimeSettingsModule::OnQuit ( const FConsoleNoArguments & ) noexcept
{
    Send( Topics::Engine::ExitRequested, FBusExitRequested{} );
    return FString( "Exit requested." );
}

/* */

Lumen::Script::TScriptResult<Lumen::FString>
Lumen::Runtime::FEngineRuntimeSettingsModule::OnStat ( const FConsoleNoArguments & ) noexcept
{
    return Parser::ToJSON( Stat );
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

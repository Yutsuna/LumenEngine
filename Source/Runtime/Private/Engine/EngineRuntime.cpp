/**
 * @file EngineRuntime.cpp
 * @brief Runtime provider composition.
 */

#include <Engine/EngineModule.hpp>
#include <Engine/EngineRuntime.hpp>
#include <Engine/EngineRuntimeLoop.hpp>

#include <Engine/Modules/EngineApplicationModule.hpp>
#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineWindowModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>

/**
 * Private
 */

namespace
{

LUMEN_FORCE_INLINE void EngineBusAdvertise ( Lumen::Runtime::FEngineBus &InBus )
{
    InBus.Advertise( Lumen::Topics::Frame::Input, "Runtime" );
    InBus.Advertise( Lumen::Topics::Frame::Update, "Runtime" );
    InBus.Advertise( Lumen::Topics::Frame::PreRender, "Runtime" );
}

} // namespace

/**
 * Public
 */

Lumen::Runtime::TRuntimeResult<Lumen::Runtime::FEngineRunSummary> Lumen::Runtime::Run ( FEngineConfig InConfig ) noexcept
{
    FEngineRuntime Runtime( std::move( InConfig ) );
    return Runtime.Run();
}

/* */

Lumen::Runtime::FEngineRuntime::FEngineRuntime ( FEngineConfig InConfig ) noexcept : Config( std::move( InConfig ) )
{
    /* */
}

/* */

Lumen::Runtime::FEngineRuntime::~FEngineRuntime () noexcept
{
    Stop();
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineRuntime::Start () noexcept
{
    if ( bStarted )
    {
        return {};
    }
    if ( bStopped ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::PreInit, ERuntimeErrorCode::InvalidState,
                               "A Runtime instance cannot be restarted after Stop." );
    }
    if ( Config.RuntimeConfig.FixedStep <= 0.0 or Config.RuntimeConfig.MaxFrameTime <= 0.0 ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::PreInit, ERuntimeErrorCode::InvalidState,
                               "Runtime timing values must be positive." );
    }

    bExitRequested = false;
    bInterrupted   = false;

    Internal::FEngineRuntimeLoop::ResetExitSignal();
    Internal::FEngineRuntimeLoop::BindExitSignals();

    EngineBusAdvertise( Bus );

    ExitSubscription = Bus.Subscribe<&FEngineRuntime::OnExitRequested>( Topics::Engine::ExitRequested, this, "Runtime",
                                                                        EBusTopicNeed::Optional );

    PopulateModules();

    TRuntimeResult<void> StartedResult = StartModules();
    if ( not StartedResult ) [[unlikely]]
    {
        FRuntimeError Error = std::move( StartedResult.Error() );
        Stop();
        return MakeUnexpected( std::move( Error ) );
    }

    TExpected<void, FBusWiringError> Validated = Bus.Validate();
    if ( not Validated ) [[unlikely]]
    {
        FString Message = std::move( Validated.Error().Message );
        Stop();
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::WiringError, std::move( Message ) );
    }

    bStarted = true;
    return {};
}

/* */

Lumen::Runtime::TRuntimeResult<Lumen::Runtime::FEngineRunSummary> Lumen::Runtime::FEngineRuntime::Run () noexcept
{
    LUMEN_TRY_EXPECT_ERROR( Start() );

    Internal::FEngineRuntimeLoop Loop( Bus, Config.RuntimeConfig, Config.RenderingConfig.MaxFrameRate, bExitRequested,
                                       bInterrupted );
    FEngineRunSummary Summary = Loop.Run();
    Stop();
    return Summary;
}

/* */

void Lumen::Runtime::FEngineRuntime::Stop () noexcept
{
    StopModules();

    Modules.clear();
    ExitSubscription.Reset();
    Bus.Detach( "Runtime" );
    bStarted = false;
    bStopped = true;

    Internal::FEngineRuntimeLoop::UnbindExitSignals();
    Internal::FEngineRuntimeLoop::ResetExitSignal();
}

/* */

void Lumen::Runtime::FEngineRuntime::RequestExit () noexcept
{
    bExitRequested = true;
    bInterrupted   = true;
}

/* */

Lumen::Runtime::FEngineBus &Lumen::Runtime::FEngineRuntime::GetBus () noexcept
{
    return Bus;
}

/* */

void Lumen::Runtime::FEngineRuntime::OnExitRequested ( const FBusExitRequested &InEvent ) noexcept
{
    static_cast<void>( InEvent );
    RequestExit();
}

/* */

void Lumen::Runtime::FEngineRuntime::PopulateModules ()
{
    if ( not Config.RuntimeConfig.bHeadless )
    {
        Modules.emplace_back( MakeUnique<FEngineApplicationModule>( Bus ) );
        Modules.emplace_back( MakeUnique<FEngineWindowModule>( Bus, Config ) );
    }

    Modules.emplace_back( MakeUnique<FEngineWorldModule>( Bus ) );
    Modules.emplace_back( MakeUnique<FEngineRendererModule>( Bus, Config ) );
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineRuntime::StartModules () noexcept
{
    for ( TUniquePtr<FEngineModule> &Module : Modules )
    {

        /**
         * INFO: Check if the module failed to start
         */

        TRuntimeResult<void> StartedResult = Module->OnStart();

        if ( not StartedResult ) [[unlikely]]
        {
            /**
             * INFO: If so then return an error; the caller rolls back with Stop.
             */

            FRuntimeError Error = std::move( StartedResult.Error() );
            return MakeUnexpected( std::move( Error ) );
        }
    }
    return {};
}

/* */

void Lumen::Runtime::FEngineRuntime::StopModules () noexcept
{
    for ( USize Index = Modules.size(); Index > 0ULL; --Index )
    {
        Modules[Index - 1ULL]->OnStop();
    }
}

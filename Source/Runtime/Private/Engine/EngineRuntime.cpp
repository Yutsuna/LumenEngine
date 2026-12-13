/**
 * @file EngineRuntime.cpp
 * @brief Runtime provider composition.
 */

#include <Engine/EngineModule.hpp>
#include <Engine/EngineRuntime.hpp>
#include <Engine/EngineRuntimeLoop.hpp>

#include <Engine/Modules/EngineApplicationModule.hpp>
#include <Engine/Modules/EngineEnvironmentModule.hpp>
#include <Engine/Modules/EngineInputModule.hpp>
#include <Engine/Modules/EngineOrbitModule.hpp>
#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineShaderModule.hpp>
#include <Engine/Modules/EngineWindowModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>

#include <cmath>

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
    return Run( std::move( InConfig ), {} );
}

/* */

Lumen::Runtime::TRuntimeResult<Lumen::Runtime::FEngineRunSummary>
Lumen::Runtime::Run ( FEngineConfig InConfig, const TDelegateCallback<FEngineRuntime &> &InConfigure ) noexcept
{
    FEngineRuntime Engine( std::move( InConfig ) );

    /**
     * INFO: The client appends its modules after the engine ones, before any Start.
     */
    if ( InConfigure.Function != nullptr )
    {
        Invoke( InConfigure.Function, InConfigure.Context, Engine );
    }

    LUMEN_TRY( Engine.Start() );
    return Engine.Run();
}

/* */

Lumen::Runtime::FEngineRuntime::FEngineRuntime ( FEngineConfig InConfig ) noexcept : Config( std::move( InConfig ) )
{
    /**
     * INFO: Engine modules are populated at construction so client modules appended
     *       through AddModule always start after them.
     */
    PopulateModules();
}

/* */

Lumen::Runtime::FEngineRuntime::~FEngineRuntime () noexcept
{
    Stop();
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineRuntime::AddModule ( TUniquePtr<FEngineModule> InModule ) noexcept
{
    if ( bStarted ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::PreInit, ERuntimeErrorCode::InvalidState,
                               "AddModule must be called before Start." );
    }

    if ( not InModule ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::PreInit, ERuntimeErrorCode::InvalidState, "AddModule requires a non-null module." );
    }

    Modules.push_back( std::move( InModule ) );
    return {};
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::Runtime::FEngineRuntime::RegisterShaderManifest ( FShaderManifest InManifest ) noexcept
{
    if ( ShaderProvider == nullptr ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::PreInit, ERuntimeErrorCode::InvalidState,
                               "Shader provider was not populated by this Runtime." );
    }
    return ShaderProvider->AddManifest( std::move( InManifest ) );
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
    if ( not std::isfinite( Config.InputConfig.MouseSensitivity ) or Config.InputConfig.MouseSensitivity < 0.0F ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::PreInit, ERuntimeErrorCode::InvalidState,
                               "Mouse sensitivity must be finite and non-negative." );
    }

    bExitRequested = false;
    bInterrupted   = false;

    Internal::FEngineRuntimeLoop::ResetExitSignal();
    Internal::FEngineRuntimeLoop::BindExitSignals();

    EngineBusAdvertise( Bus );

    ExitSubscription = Bus.Subscribe<&FEngineRuntime::OnExitRequested>( Topics::Engine::ExitRequested, this, "Runtime",
                                                                        EBusTopicNeed::Optional );

    /**
     * INFO: Drain the bootstrap shader-manifest registry into the provider before any module
     *       starts, so generated module manifests are loadable from the first game OnStart.
     */

    if ( not GetShaderManifests().empty() )
    {
        TRuntimeResult<void> Registered = ShaderProvider->AddManifests( GetShaderManifests() );
        if ( not Registered ) [[unlikely]]
        {
            FRuntimeError Error = std::move( Registered ).Error();
            Stop();
            return MakeUnexpected( std::move( Error ) );
        }
    }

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

    /**
     * INFO: The registry is cleared only now that the whole Start succeeded, so a failed
     *       Start (modules or wiring) leaves the manifests drainable by a new Runtime.
     */

    ClearShaderManifests();
    bStarted = true;
    return {};
}

/* */

Lumen::Runtime::TRuntimeResult<Lumen::Runtime::FEngineRunSummary> Lumen::Runtime::FEngineRuntime::Run () noexcept
{
    LUMEN_TRY( Start() );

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

    ShaderProvider = nullptr;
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

    /**
     * INFO: Start/stop ordering contract for action registrations: the Input provider starts
     *       before every subscribing module (providers precede clients in this list) and stops
     *       after them (reverse order), so register/unregister requests always find it alive in
     *       the stock composition. Manual compositions own the same ordering.
     */
    Modules.emplace_back( MakeUnique<FEngineInputModule>( Bus, Config ) );

    Modules.emplace_back( MakeUnique<FEngineWorldModule>( Bus ) );

    TUniquePtr<FEngineShaderModule> ShaderModule = MakeUnique<FEngineShaderModule>( Bus );
    ShaderProvider                               = ShaderModule.Get();
    Modules.emplace_back( std::move( ShaderModule ) );

    /**
     * INFO: Environment precedes the renderer provider: the renderer retains its pointer for
     *       the open-time pull, and reverse-order stop then shuts the renderer down first.
     */
    TUniquePtr<FEngineEnvironmentModule> EnvironmentModule = MakeUnique<FEngineEnvironmentModule>( Bus );
    FEngineEnvironmentModule *EnvironmentProvider          = EnvironmentModule.Get();
    Modules.emplace_back( std::move( EnvironmentModule ) );

    Modules.emplace_back( MakeUnique<FEngineRendererModule>( Bus, Config, EnvironmentProvider, ShaderProvider ) );
    Modules.emplace_back( MakeUnique<FEngineOrbitModule>( Bus, Config ) );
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

/**
 * @file EngineRuntime.cpp
 * @brief Runtime provider composition.
 */

#include <Engine/EngineModule.hpp>
#include <Engine/EnginePlugin.hpp>
#include <Engine/EnginePluginOrder.hpp>
#include <Engine/EngineRuntime.hpp>
#include <Engine/EngineRuntimeLoop.hpp>

#include <Engine/Modules/EngineApplicationModule.hpp>
#include <Engine/Modules/EngineEnvironmentModule.hpp>
#include <Engine/Modules/EngineInputModule.hpp>
#include <Engine/Modules/EngineOrbitModule.hpp>
#include <Engine/Modules/EngineRendererModule.hpp>
#include <Engine/Modules/EngineRendererSettingsModule.hpp>
#include <Engine/Modules/EngineRuntimeSettingsModule.hpp>
#include <Engine/Modules/EngineShaderModule.hpp>
#include <Engine/Modules/EngineWindowModule.hpp>
#include <Engine/Modules/EngineWorldModule.hpp>

#include <Algo/Any.hpp>
#include <Algo/Find.hpp>
#include <Algo/ForEach.hpp>
#include <Errors/RuntimeErrorConversion.hpp>
#include <Logging/Logger.hpp>
#include <String/StringUtils.hpp>

#include <cmath>
#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogRuntimeModules, "RuntimeModules" );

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
    InBus.Advertise( Lumen::Topics::Engine::ModuleAttached, "Runtime" );
    InBus.Advertise( Lumen::Topics::Engine::ModuleDetached, "Runtime" );
    InBus.Advertise( Lumen::Topics::Engine::ModuleAttachFailed, "Runtime" );
    InBus.Advertise( Lumen::Topics::Engine::ExitRequested, "Runtime" );
    InBus.Advertise( Lumen::Topics::Engine::DetachModule, "Runtime" );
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
    ProviderCount = Modules.size();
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
        if ( InModule )
        {
            InModule->Abandon();
        }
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

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineRuntime::AttachModule ( TUniquePtr<FEngineModule> InModule ) noexcept
{
    if ( not InModule ) [[unlikely]]
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState, "AttachModule requires a non-null module." );
    }

    const FStringView Name = InModule->GetName();
    if ( bStopped or IsModuleNameTaken( Name ) ) [[unlikely]]
    {
        FString Message = bStopped ? FString( "AttachModule: the Runtime is stopped." )
                                   : std::format( "AttachModule: the module name '{}' is not available.", Name );
        InModule->Abandon();
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState, std::move( Message ) );
    }

    FString OwnedName( Name );
    PendingModuleChanges.push_back( FModuleChange{ .Name = std::move( OwnedName ), .Module = std::move( InModule ) } );
    return {};
}

/* */

void Lumen::Runtime::FEngineRuntime::DetachModule ( const FStringView InName ) noexcept
{
    if ( not bStopped )
    {
        PendingModuleChanges.push_back( FModuleChange{ .Name = FString( InName ), .Module = {} } );
    }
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

    TRuntimeResult<void> Composed = ComposePlugins();
    if ( not Composed ) [[unlikely]]
    {
        FRuntimeError Error = std::move( Composed ).Error();
        Stop();
        return MakeUnexpected( std::move( Error ) );
    }

    Internal::FEngineRuntimeLoop::ResetExitSignal();
    Internal::FEngineRuntimeLoop::BindExitSignals();

    EngineBusAdvertise( Bus );

    ExitSubscription   = Bus.Subscribe<&FEngineRuntime::OnExitRequested>( Topics::Engine::ExitRequested, this, "Runtime",
                                                                          EBusTopicNeed::Optional );
    AttachSubscription = Bus.Respond( Topics::Engine::AttachModule,
                                      [this] ( const FBusRequestContext &, const FEngineModuleFactory &InFactory ) noexcept
    {
        return OnAttachModuleRequested( InFactory );
    }, "Runtime" );
    DetachSubscription = Bus.Subscribe<&FEngineRuntime::OnDetachModuleRequested>( Topics::Engine::DetachModule, this, "Runtime",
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
    FEngineRunSummary Summary = Loop.Run( TDelegateCallback<>{ .Context  = this,
                                                               .Function = [] ( void *const InContext )
    {
        static_cast<FEngineRuntime *>( InContext )->ApplyModuleChanges();
    } } );
    Stop();
    return Summary;
}

/* */

void Lumen::Runtime::FEngineRuntime::Stop () noexcept
{
    /**
     * INFO: Latched first: a module stopping below cannot queue further attaches.
     */
    bStopped = true;
    StopModules();

    Algo::ForEach( PendingModuleChanges, [] ( FModuleChange &InChange ) noexcept
    {
        if ( InChange.Module )
        {
            InChange.Module->Abandon();
        }
    } );
    PendingModuleChanges.clear();

    ShaderProvider = nullptr;
    AttachedModules.clear();
    Modules.clear();
    ExitSubscription.Reset();
    AttachSubscription.Reset();
    DetachSubscription.Reset();
    Bus.Detach( "Runtime" );
    bStarted = false;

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

Lumen::Runtime::TRuntimeResult<void>
Lumen::Runtime::FEngineRuntime::OnAttachModuleRequested ( const FEngineModuleFactory &InFactory ) noexcept
{
    const auto Refuse = [&InFactory] ( const FStringView InReason ) noexcept
    {
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::InvalidState,
                               std::format( "Engine.AttachModule '{}': {}", InFactory.Name, InReason ) );
    };

    /**
     * INFO: Checked before building: a refused request constructs nothing.
     */
    if ( not InFactory.Create or IsModuleNameTaken( InFactory.Name ) ) [[unlikely]]
    {
        return Refuse( "a factory and an available name are required." );
    }

    TUniquePtr<FEngineModule> Module = InFactory.Create( Bus );
    if ( Module and Module->GetName() != static_cast<FStringView>( InFactory.Name ) ) [[unlikely]]
    {
        Module->Abandon();
        return Refuse( "the factory built a module with another name." );
    }
    return AttachModule( std::move( Module ) );
}

/* */

void Lumen::Runtime::FEngineRuntime::OnDetachModuleRequested ( const FEngineModuleRef &InModule ) noexcept
{
    DetachModule( InModule.Name );
}

/* */

Lumen::Bool Lumen::Runtime::FEngineRuntime::IsModuleNameTaken ( const FStringView InName ) const noexcept
{
    /**
     * INFO: "Runtime" is the bus owner of this composition root, detached like a module name.
     */
    if ( InName.empty() or InName == "Runtime" )
    {
        return true;
    }

    const auto HasName = [InName] ( const TUniquePtr<FEngineModule> &InModule ) noexcept -> Bool
    {
        return InModule->GetName() == InName;
    };
    Bool bTaken = Algo::AnyOf( Modules, HasName ) or Algo::AnyOf( AttachedModules, HasName );

    Algo::ForEach( PendingModuleChanges, [this, InName, &HasName, &bTaken] ( const FModuleChange &InChange ) noexcept
    {
        if ( static_cast<FStringView>( InChange.Name ) != InName )
        {
            return;
        }
        if ( InChange.Module )
        {
            bTaken = true;
            return;
        }
        /** NOTE: A queued detach frees the name only of an attached (or queued) module. */
        bTaken = Algo::AnyOf( Modules, HasName );
    } );
    return bTaken;
}

/* */

void Lumen::Runtime::FEngineRuntime::ApplyModuleChanges () noexcept
{
    /**
     * INFO: The count is fixed up front: what a starting or stopping module queues waits for the
     *       next boundary. Entries are popped one at a time so the queue stays an exact picture
     *       of what is still to come.
     */
    for ( USize Remaining = PendingModuleChanges.size(); Remaining > 0ULL; --Remaining )
    {
        FModuleChange Change = std::move( PendingModuleChanges.front() );
        PendingModuleChanges.erase( PendingModuleChanges.begin() );
        if ( Change.Module )
        {
            StartAttachedModule( std::move( Change.Module ) );
        }
        else
        {
            StopAttachedModule( Change.Name );
        }
    }
}

/* */

void Lumen::Runtime::FEngineRuntime::StartAttachedModule ( TUniquePtr<FEngineModule> InModule ) noexcept
{
    /**
     * INFO: Listed before OnStart so the name is taken while the module starts.
     */
    FEngineModule &Module = *InModule;
    AttachedModules.push_back( std::move( InModule ) );
    const FString Name( Module.GetName() );

    TRuntimeResult<void> Result = Module.OnStart().AndThen( [this, &Module, &Name] () noexcept -> TRuntimeResult<void>
    {
        TExpected<void, FBusWiringError> Validated = Bus.Validate( Name );
        if ( Validated ) [[likely]]
        {
            return {};
        }
        Module.OnStop();
        return RuntimeFailure( ERuntimeStage::Init, ERuntimeErrorCode::WiringError, std::move( Validated.Error().Message ) );
    } );

    if ( Result ) [[likely]]
    {
        LUMEN_LOG_INFO( LogRuntimeModules, "Module '{}' attached.", Name );
        Bus.Publish( Topics::Engine::ModuleAttached, FEngineModuleRef{ .Name = Name } );
        return;
    }

    std::erase_if( AttachedModules, [&Module] ( const TUniquePtr<FEngineModule> &InAttached ) noexcept -> Bool
    {
        return InAttached.Get() == &Module;
    } );
    LUMEN_LOG_ERROR( LogRuntimeModules, "Module '{}' not attached: {}", Name, Result.Error().Message );
    Bus.Publish( Topics::Engine::ModuleAttachFailed, FEngineModuleFailure{ .Name = Name, .Error = std::move( Result.Error() ) } );
}

/* */

void Lumen::Runtime::FEngineRuntime::StopAttachedModule ( const FStringView InName ) noexcept
{
    TUniquePtr<FEngineModule> *const Found =
        Algo::FindIf( AttachedModules, [InName] ( const TUniquePtr<FEngineModule> &InModule ) noexcept -> Bool
    {
        return InModule->GetName() == InName;
    } );
    if ( Found == nullptr ) [[unlikely]]
    {
        LUMEN_LOG_WARNING( LogRuntimeModules, "Detach ignored: '{}' is not an attached module.", InName );
        return;
    }

    FEngineModule *const Module = Found->Get();
    Module->OnStop();
    std::erase_if( AttachedModules, [Module] ( const TUniquePtr<FEngineModule> &InAttached ) noexcept -> Bool
    {
        return InAttached.Get() == Module;
    } );
    LUMEN_LOG_INFO( LogRuntimeModules, "Module '{}' detached.", InName );
    Bus.Publish( Topics::Engine::ModuleDetached, FEngineModuleRef{ .Name = FString( InName ) } );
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

Lumen::Runtime::TRuntimeResult<void> Lumen::Runtime::FEngineRuntime::ComposePlugins () noexcept
{
    const TSpan<const FEnginePluginDesc> Plugins = GetEnginePlugins();
    LUMEN_EXPECT( Order, Internal::OrderEnginePlugins( Plugins ) );

    USize InsertAt = ProviderCount;
    for ( const UInt32 PluginIndex : Order )
    {
        const FEnginePluginDesc &Plugin = Plugins[PluginIndex];
        if ( IsModuleNameTaken( Plugin.Name ) ) [[unlikely]]
        {
            return RuntimeFailure( ERuntimeStage::PreInit, ERuntimeErrorCode::WiringError,
                                   std::format( "Plugin '{}': the module name is not available.", Plugin.Name ) );
        }

        TUniquePtr<FEngineModule> Module = Plugin.Create( Bus, Config );
        if ( not Module )
        {
            LUMEN_LOG_INFO( LogRuntimeModules, "Plugin '{}' left out of this composition.", Plugin.Name );
            continue;
        }
        if ( Module->GetName() != Plugin.Name ) [[unlikely]]
        {
            Module->Abandon();
            return RuntimeFailure( ERuntimeStage::PreInit, ERuntimeErrorCode::WiringError,
                                   std::format( "Plugin '{}': the factory built a module with another name.", Plugin.Name ) );
        }
        Modules.insert( Modules.begin() + static_cast<ISize>( InsertAt ), std::move( Module ) );
        ++InsertAt;
        LUMEN_LOG_INFO( LogRuntimeModules, "Plugin '{}' composed.", Plugin.Name );
    }

    /**
     * INFO: The Runtime's own console surface goes after the plugins (the console is one) and
     *       before the clients, so its registrations find the provider and stop while it still
     *       listens. It edits the configuration fields the loop reads every frame; the renderer's
     *       console surface follows it and talks to the renderer provider only through the bus.
     */
    Modules.insert(
        Modules.begin() + static_cast<ISize>( InsertAt ),
        MakeUnique<FEngineRuntimeSettingsModule>( Bus, Config.RenderingConfig.MaxFrameRate, Config.RuntimeConfig.MaxFrameTime ) );
    ++InsertAt;
    Modules.insert( Modules.begin() + static_cast<ISize>( InsertAt ), MakeUnique<FEngineRendererSettingsModule>( Bus ) );

    /**
     * INFO: A section nobody reads is most likely a misspelled plugin name.
     */
    Algo::ForEach( Config.PluginConfigs.Keys, [Plugins] ( const FString &InSection ) noexcept
    {
        const Bool bKnown = Algo::AnyOf( Plugins, [&InSection] ( const FEnginePluginDesc &InPlugin ) noexcept -> Bool
        {
            return EqualsIgnoreCase( InPlugin.Name, InSection );
        } );
        if ( not bKnown ) [[unlikely]]
        {
            LUMEN_LOG_WARNING( LogRuntimeModules, "PluginConfigs.{} ignored: no linked plugin has that name.", InSection );
        }
    } );
    return {};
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
    const auto StopReversed = [] ( TVector<TUniquePtr<FEngineModule>> &InModules ) noexcept
    {
        for ( USize Index = InModules.size(); Index > 0ULL; --Index )
        {
            InModules[Index - 1ULL]->OnStop();
        }
    };
    StopReversed( AttachedModules );
    StopReversed( Modules );
}

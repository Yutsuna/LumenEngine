/**
 * @file ScriptingModule.cpp
 * @brief The scripting provider.
 */

#include <ScriptingModule.hpp>

#include <Console/ConsoleRegistrar.hpp>

#include <Engine/EnginePlugin.hpp>

#include <Filesystem/IFileSystem.hpp>
#include <Filesystem/Path.hpp>

#include <Logging/Logger.hpp>

#include <String/StringUtils.hpp>

#include <lua.hpp>

#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogScripting, "Scripting" );

/**
 * Private
 */

namespace
{

/** @brief The configured paths, with the ones left empty resolved beside the executable. */
Lumen::Scripting::FModManagerSettings MakeModSettings ( const Lumen::Scripting::FScriptingConfig &InConfig,
                                                        const Lumen::Bool bInHotReload )
{
    const Lumen::TOptional<Lumen::Filesystem::FPath> Executable = Lumen::Filesystem::GetExecutableDirectory();
    const Lumen::Filesystem::FPath Base                         = Executable ? *Executable : Lumen::Filesystem::FPath();

    Lumen::Scripting::FModManagerSettings Settings;
    Settings.ModRoots            = InConfig.ModRoots;
    Settings.TemplateDirectory   = InConfig.ModTemplateDirectory;
    Settings.StdLibraryDirectory = InConfig.StdLibraryDirectory;
    if ( Settings.ModRoots.empty() )
    {
        Settings.ModRoots.push_back( ( Base / "Mods" ).ToString() );
    }
    if ( Settings.TemplateDirectory.empty() )
    {
        Settings.TemplateDirectory = ( Base / "Lumen/ModTemplate" ).ToString();
    }
    if ( Settings.StdLibraryDirectory.empty() )
    {
        Settings.StdLibraryDirectory = ( Base / "Lumen/Scripts/Std" ).ToString();
    }
    Settings.InstructionBudget = InConfig.ModInstructionBudget;
    Settings.MemoryBudgetBytes = InConfig.ModMemoryBudgetBytes;
    Settings.PollSeconds       = InConfig.ModPollSeconds;
    Settings.bHotReload        = bInHotReload;
    Settings.bLoadOnStart      = InConfig.bLoadMods;
    return Settings;
}

/** @brief The console's own context: its language and budgets are the mods', its library the standard one. */
Lumen::Scripting::FScriptReplSettings MakeReplSettings ( const Lumen::Scripting::FScriptingConfig &InConfig )
{
    const Lumen::Scripting::FModManagerSettings Mods = MakeModSettings( InConfig, false );

    Lumen::Scripting::FScriptReplSettings Settings;
    Settings.Language            = InConfig.ConsoleLanguage;
    Settings.StdLibraryDirectory = Mods.StdLibraryDirectory;
    Settings.InstructionBudget   = InConfig.ModInstructionBudget;
    Settings.MemoryBudgetBytes   = InConfig.ModMemoryBudgetBytes;
    return Settings;
}

} // namespace

/**
 * Public
 */

Lumen::Scripting::FScriptingModule::FScriptingModule ( Runtime::FEngineBus &InBus,
                                                       const Runtime::FEngineConfig &InConfig ) noexcept
    : FScriptingModule( InBus, InConfig, Filesystem::GetDefaultFileSystem() )
{
    /* */
}

/* */

Lumen::Scripting::FScriptingModule::FScriptingModule ( Runtime::FEngineBus &InBus,
                                                       const Runtime::FEngineConfig &InConfig,
                                                       Filesystem::IFileSystem &InFileSystem ) noexcept
    : FEngineModule( InBus ), Settings( ReadSettings( InConfig, GetName(), ConfigStatus ) ),
      Mods( InBus, InFileSystem, Languages, MakeModSettings( Settings, InConfig.RuntimeConfig.bEnableHotReload ) ),
      Repl( InBus, InFileSystem, Languages, Mods, MakeReplSettings( Settings ) ), ConsoleCommands( InBus, Languages ),
      ModCommands( Mods ), ReplCommands( InFileSystem, Languages, Repl )
{
    /* */
}

/**
 * Private
 */

Lumen::Scripting::FScriptingConfig Lumen::Scripting::FScriptingModule::ReadSettings (
    const Runtime::FEngineConfig &InConfig, const FStringView InPlugin, Runtime::TRuntimeResult<void> &OutStatus ) noexcept
{
    FScriptingConfig Settings;
    OutStatus = Runtime::ReadPluginConfig( InConfig, InPlugin, Settings );
    return Settings;
}

/* */

Lumen::Runtime::TRuntimeResult<void> Lumen::Scripting::FScriptingModule::OnStartImpl () noexcept
{
    LUMEN_TRY( ConfigStatus );
    if ( not Settings.bEnabled )
    {
        LUMEN_LOG_DISPLAY( LogScripting, "Scripting is disabled (Scripting.bEnabled)." );
        return {};
    }

    Advertise( Topics::Scripting::UnregisterOwner );
    Subscribe( Topics::Scripting::UnregisterOwner, this, &FScriptingModule::OnUnregisterOwner );
    Respond( Topics::Scripting::RegisterLanguage, this, &FScriptingModule::OnRegisterLanguage );
    Respond( Topics::Scripting::FindLanguage, this, &FScriptingModule::OnFindLanguage );

    /**
     * INFO: The mod events are all Optional but ModFailed, which this module publishes through its manager: a bare bus
     *       without the Runtime (no frame loop, no live attach) still starts, with mods that never load.
     */
    Advertise( Topics::Scripting::ModFailed );
    Advertise( Topics::Scripting::AttachedModChanged, FAttachedMod{} );
    Subscribe( Topics::Scripting::ModFailed, this, &FScriptingModule::OnModFailed );
    Subscribe( Topics::Engine::ModuleAttached, this, &FScriptingModule::OnModuleAttached, Runtime::EBusTopicNeed::Optional );
    Subscribe( Topics::Engine::ModuleDetached, this, &FScriptingModule::OnModuleDetached, Runtime::EBusTopicNeed::Optional );
    Subscribe( Topics::Engine::ModuleAttachFailed, this, &FScriptingModule::OnModuleAttachFailed,
               Runtime::EBusTopicNeed::Optional );
    Subscribe( Topics::Frame::Update, this, &FScriptingModule::OnFrameUpdate, Runtime::EBusTopicNeed::Optional );
    Respond( Topics::Scripting::ExecuteInMod, this, &FScriptingModule::OnExecuteInMod );

    LUMEN_TRY( Languages.Register( LuaLanguage, GetName() ) );
    LUMEN_LOG_DISPLAY( LogScripting, "Language '{}' registered ({}).", LuaLanguage.GetName(), LUA_RELEASE );

    Mods.Discover();

    Runtime::FConsoleRegistrar Console{ GetProviderScope() };
    LUMEN_TRY( ConsoleCommands.Register( Console ) );
    LUMEN_TRY( ModCommands.Register( Console ) );
    LUMEN_TRY( ReplCommands.Register( Console ) );

    LUMEN_LOG_DISPLAY( LogScripting, "Scripting ready." );
    return {};
}

/* */

void Lumen::Scripting::FScriptingModule::OnStopImpl () noexcept
{
    /** NOTE: The engine has stopped the mods already: they are attached modules, which stop before the providers. */
    Repl.Shutdown();
    Mods.Shutdown();
    Languages.Clear();
}

/* */

Lumen::Runtime::TRuntimeResult<void>
Lumen::Scripting::FScriptingModule::OnRegisterLanguage ( const Runtime::FBusRequestContext &InContext,
                                                         const FScriptLanguageRegistration &InRegistration ) noexcept
{
    if ( InRegistration.Language == nullptr ) [[unlikely]]
    {
        return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidDesc,
                                        "A script language registration needs a language." );
    }
    if ( InContext.Caller.empty() ) [[unlikely]]
    {
        return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidDesc,
                                        "A script language is registered by a module, not by a caller-less request." );
    }

    LUMEN_TRY( Languages.Register( *InRegistration.Language, InContext.Caller ) );
    LUMEN_LOG_DISPLAY( LogScripting, "Language '{}' registered by '{}'.", InRegistration.Language->GetName(), InContext.Caller );
    return {};
}

/* */

Lumen::Scripting::FScriptLanguageResult
Lumen::Scripting::FScriptingModule::OnFindLanguage ( const Runtime::FBusRequestContext & /** InContext */,
                                                     const FScriptLanguageQuery &InQuery ) noexcept
{
    if ( InQuery.Name.empty() and InQuery.Extension.empty() ) [[unlikely]]
    {
        return MakeUnexpected( Runtime::FRuntimeError{ .Stage   = Runtime::ERuntimeStage::Init,
                                                       .Code    = Runtime::ERuntimeErrorCode::InvalidDesc,
                                                       .Message = "A language is found by its name or its file extension." } );
    }

    IScriptLanguage *const Language =
        InQuery.Name.empty() ? Languages.FindByExtension( InQuery.Extension ) : Languages.FindByName( InQuery.Name );
    if ( Language == nullptr )
    {
        return MakeUnexpected(
            Runtime::FRuntimeError{ .Stage   = Runtime::ERuntimeStage::Init,
                                    .Code    = Runtime::ERuntimeErrorCode::ServiceUnavailable,
                                    .Message = std::format( "No script language is registered for {} '{}'.",
                                                            InQuery.Name.empty() ? "the extension" : "the name",
                                                            InQuery.Name.empty() ? InQuery.Extension : InQuery.Name ) } );
    }
    return FScriptLanguageRef{ .Language = Language };
}

/* */

void Lumen::Scripting::FScriptingModule::OnUnregisterOwner ( const FServiceOwnerRelease &InRelease ) noexcept
{
    Languages.ReleaseOwner( InRelease.Owner );
}

Lumen::Scripting::FModExecuteResult
Lumen::Scripting::FScriptingModule::OnExecuteInMod ( const Runtime::FBusRequestContext & /** InContext */,
                                                     const FModExecuteRequest &InRequest ) noexcept
{
    return Repl.Run( InRequest );
}

/* */

void Lumen::Scripting::FScriptingModule::OnFrameUpdate ( const Runtime::FBusFrameTick &InTick ) noexcept
{
    Mods.Tick( InTick.DeltaSeconds );
}

/* */

void Lumen::Scripting::FScriptingModule::OnModuleAttached ( const FEngineModuleRef &InModule ) noexcept
{
    Mods.OnModuleAttached( InModule );
}

/* */

void Lumen::Scripting::FScriptingModule::OnModuleDetached ( const FEngineModuleRef &InModule ) noexcept
{
    Mods.OnModuleDetached( InModule );
}

/* */

void Lumen::Scripting::FScriptingModule::OnModuleAttachFailed ( const FEngineModuleFailure &InFailure ) noexcept
{
    Mods.OnModuleAttachFailed( InFailure );
}

/* */

void Lumen::Scripting::FScriptingModule::OnModFailed ( const FModFailure &InFailure ) noexcept
{
    Mods.OnModFailed( InFailure );
}

/**
 * Registration
 */

LUMEN_REGISTER_ENGINE_PLUGIN( Lumen::Scripting::FScriptingModule )

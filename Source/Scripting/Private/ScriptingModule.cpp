/**
 * @file ScriptingModule.cpp
 * @brief The scripting provider.
 */

#include <ScriptingModule.hpp>

#include <Console/ConsoleRegistrar.hpp>

#include <Filesystem/IFileSystem.hpp>
#include <Filesystem/Path.hpp>

#include <Logging/Logger.hpp>

#include <lua.hpp>

#include <format>

LUMEN_LOG_DEFINE_CATEGORY( LogScripting, "Scripting" );

/**
 * Private
 */

namespace
{

/** @brief The configured path, or InDefault beside the executable, where the build packages the engine content. */
Lumen::FString ResolvePath ( const Lumen::FString &InConfigured, const Lumen::FStringView InDefault ) noexcept
{
    if ( not InConfigured.empty() )
    {
        return InConfigured;
    }
    return ( Lumen::Filesystem::GetExecutableDirectory().ValueOr( Lumen::Filesystem::FPath() ) / InDefault ).ToString();
}

/* */

Lumen::Scripting::FScriptContextSettings MakeContextSettings ( const Lumen::Scripting::FScriptingConfig &InConfig ) noexcept
{
    return { .StdLibraryDirectory = ResolvePath( InConfig.StdLibraryDirectory, "Lumen/Scripts/Std" ),
             .InstructionBudget   = InConfig.ModInstructionBudget,
             .MemoryBudgetBytes   = InConfig.ModMemoryBudgetBytes };
}

/* */

Lumen::Scripting::FModManagerSettings MakeModSettings ( const Lumen::Scripting::FScriptingConfig &InConfig,
                                                        const Lumen::Bool bInHotReload ) noexcept
{
    return { .ModRoots =
                 InConfig.ModRoots.empty() ? Lumen::TVector<Lumen::FString>{ ResolvePath( {}, "Mods" ) } : InConfig.ModRoots,
             .TemplateDirectory = ResolvePath( InConfig.ModTemplateDirectory, "Lumen/ModTemplate" ),
             .PollSeconds       = InConfig.ModPollSeconds,
             .bHotReload        = bInHotReload,
             .bLoadOnStart      = InConfig.bLoadMods };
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
    : FEngineModule( InBus, LUMEN_MODULE_NAME ), Settings( InConfig, GetName() ),
      Contexts( InFileSystem, Languages, MakeContextSettings( *Settings ) ),
      Mods( InBus, InFileSystem, Contexts, MakeModSettings( *Settings, InConfig.RuntimeConfig.bEnableHotReload ) ),
      Repl( InBus, Contexts, Mods, Settings->ConsoleLanguage ), ConsoleCommands( InBus, Languages ), ModCommands( Mods ),
      ReplCommands( InFileSystem, Languages, Repl )
{
    /* */
}

/**
 * Private
 */

Lumen::Runtime::TRuntimeResult<void> Lumen::Scripting::FScriptingModule::OnStartImpl () noexcept
{
    LUMEN_TRY( Settings.GetStatus() );
    if ( not Settings->bEnabled )
    {
        LUMEN_LOG_DISPLAY( LogScripting, "Scripting is disabled (Scripting.bEnabled)." );
        return {};
    }

    Advertise( Topics::Scripting::UnregisterOwner );
    Subscribe( Topics::Scripting::UnregisterOwner, this, &FScriptingModule::OnUnregisterOwner );
    Respond( Topics::Scripting::RegisterLanguage, this, &FScriptingModule::OnRegisterLanguage );
    Respond( Topics::Scripting::FindLanguage, this, &FScriptingModule::OnFindLanguage );

    Advertise( Topics::Scripting::ModFailed );
    Advertise( Topics::Scripting::AttachedModChanged, FAttachedMod{} );

    /**
     * INFO: All Optional: a bare bus without the Runtime (no frame loop, no live attach) still starts, with mods that
     *       never load.
     */
    constexpr auto Optional = Runtime::EBusTopicNeed::Optional;
    Subscribe( Topics::Engine::ModuleAttached, &Mods.GetLoader(), &FModLoader::OnModuleAttached, Optional );
    Subscribe( Topics::Engine::ModuleDetached, &Mods.GetLoader(), &FModLoader::OnModuleDetached, Optional );
    Subscribe( Topics::Engine::ModuleAttachFailed, &Mods.GetLoader(), &FModLoader::OnModuleAttachFailed, Optional );
    Subscribe( Topics::Frame::Update, &Mods, &FModManager::OnFrameUpdate, Optional );
    Respond( Topics::Scripting::ExecuteInMod, this, &FScriptingModule::OnExecuteInMod );

    LUMEN_TRY( Languages.Register( LuaLanguage, GetName() ) );
    LUMEN_LOG_DISPLAY( LogScripting, "Language '{}' registered ({}).", LuaLanguage.GetName(), LUA_RELEASE );

    Mods.GetCatalog().Discover();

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

    LUMEN_EXPECT( Owner, RequireServiceOwner( InContext, Topics::Scripting::RegisterLanguage.Name ) );
    LUMEN_TRY( Languages.Register( *InRegistration.Language, Owner ) );
    LUMEN_LOG_DISPLAY( LogScripting, "Language '{}' registered by '{}'.", InRegistration.Language->GetName(), Owner );
    return {};
}

/* */

Lumen::Scripting::FScriptLanguageResult
Lumen::Scripting::FScriptingModule::OnFindLanguage ( const Runtime::FBusRequestContext & /** InContext */,
                                                     const FScriptLanguageQuery &InQuery ) noexcept
{
    if ( InQuery.Name.empty() and InQuery.Extension.empty() ) [[unlikely]]
    {
        return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::InvalidDesc,
                                        "A language is found by its name or its file extension." );
    }

    IScriptLanguage *const Language =
        InQuery.Name.empty() ? Languages.FindByExtension( InQuery.Extension ) : Languages.FindByName( InQuery.Name );
    if ( Language == nullptr )
    {
        return Runtime::RuntimeFailure( Runtime::ERuntimeStage::Init, Runtime::ERuntimeErrorCode::ServiceUnavailable,
                                        std::format( "No script language is registered for {} '{}'.",
                                                     InQuery.Name.empty() ? "the extension" : "the name",
                                                     InQuery.Name.empty() ? InQuery.Extension : InQuery.Name ) );
    }
    return FScriptLanguageRef{ .Language = Language };
}

/* */

void Lumen::Scripting::FScriptingModule::OnUnregisterOwner ( const FServiceOwnerRelease &InRelease ) noexcept
{
    Languages.ReleaseOwner( InRelease.Owner );
}

/* */

Lumen::Scripting::FModExecuteResult
Lumen::Scripting::FScriptingModule::OnExecuteInMod ( const Runtime::FBusRequestContext & /** InContext */,
                                                     const FModExecuteRequest &InRequest ) noexcept
{
    return Repl.Run( InRequest );
}

/**
 * Registration
 */

LUMEN_REGISTER_ENGINE_PLUGIN( Lumen::Scripting::FScriptingModule )

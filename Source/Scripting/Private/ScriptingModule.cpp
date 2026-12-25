/**
 * @file ScriptingModule.cpp
 * @brief The scripting provider.
 */

#include <ScriptingModule.hpp>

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

/** @brief The configured roots, or the mods of this game: those of the other games beside it are not its own. */
Lumen::TVector<Lumen::FString> ResolveModRoots ( const Lumen::TVector<Lumen::FString> &InConfigured ) noexcept
{
    if ( not InConfigured.empty() )
    {
        return InConfigured;
    }
    const Lumen::Filesystem::FPath Resources =
        Lumen::Filesystem::GetExecutableResourceDirectory().ValueOr( Lumen::Filesystem::FPath() );
    return { ( Resources / "Mods" ).ToString() };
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
    return { .ModRoots          = ResolveModRoots( InConfig.ModRoots ),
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
      Repl( InBus, InFileSystem, Languages, Contexts, Mods, Settings->ConsoleLanguage )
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
    Respond( Topics::Scripting::Execute, this, &FScriptingModule::OnExecute );
    Respond( Topics::Scripting::RunFile, this, &FScriptingModule::OnRunFile );
    Respond( Topics::Scripting::Complete, this, &FScriptingModule::OnComplete );
    Respond( Topics::Scripting::GetPrompt, this, &FScriptingModule::OnGetPrompt );
    Respond( Topics::Scripting::ListLanguages, this, &FScriptingModule::OnListLanguages );
    Respond( Topics::Mod::List, this, &FScriptingModule::OnListMods );
    Respond( Topics::Mod::New, this, &FScriptingModule::OnNewMod );
    Respond( Topics::Mod::Load, this, &FScriptingModule::OnLoadMod );
    Respond( Topics::Mod::Unload, this, &FScriptingModule::OnUnloadMod );
    Respond( Topics::Mod::Reload, this, &FScriptingModule::OnReloadMod );
    Respond( Topics::Mod::GetDirectory, this, &FScriptingModule::OnGetModDirectory );
    Respond( Topics::Mod::Attach, this, &FScriptingModule::OnAttachMod );
    Respond( Topics::Mod::Detach, this, &FScriptingModule::OnDetachMod );
    Respond( Topics::Mod::Grant, this, &FScriptingModule::OnGrantMod );

    LUMEN_TRY( Languages.Register( LuaLanguage, GetName() ) );
    LUMEN_LOG_DISPLAY( LogScripting, "Language '{}' registered ({}).", LuaLanguage.GetName(), LUA_RELEASE );

    Mods.GetCatalog().Discover();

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

Lumen::Scripting::FScriptExecuteResult
Lumen::Scripting::FScriptingModule::OnExecute ( const Runtime::FBusRequestContext & /** InContext */,
                                                const FScriptExecuteRequest &InRequest ) noexcept
{
    return Repl.Run( InRequest );
}

/* */

Lumen::Scripting::FScriptExecuteResult
Lumen::Scripting::FScriptingModule::OnRunFile ( const Runtime::FBusRequestContext & /** InContext */,
                                                const FScriptRunFileRequest &InRequest ) noexcept
{
    return Repl.RunFile( InRequest );
}

/* */

Lumen::TVector<Lumen::FString>
Lumen::Scripting::FScriptingModule::OnComplete ( const Runtime::FBusRequestContext & /** InContext */,
                                                 const FString &InText ) noexcept
{
    return Repl.Complete( InText );
}

/* */

Lumen::Scripting::FScriptPrompt
Lumen::Scripting::FScriptingModule::OnGetPrompt ( const Runtime::FBusRequestContext & /** InContext */,
                                                  const FScriptEmptyQuery & /** InQuery */ ) noexcept
{
    return FScriptPrompt{ .Text = Repl.GetPrompt() };
}

/* */

Lumen::Scripting::FScriptLanguageList
Lumen::Scripting::FScriptingModule::OnListLanguages ( const Runtime::FBusRequestContext & /** InContext */,
                                                      const FScriptEmptyQuery & /** InQuery */ ) noexcept
{
    FScriptLanguageList Reply;
    for ( const IScriptLanguage *const Language : Languages.List() )
    {
        FScriptLanguageInfo &Info =
            Reply.Languages.emplace_back( FScriptLanguageInfo{ .Name = FString( Language->GetName() ), .Extensions = {} } );
        for ( const FStringView Extension : Language->GetExtensions() )
        {
            Info.Extensions.emplace_back( Extension );
        }
    }
    return Reply;
}

/* */

Lumen::Scripting::FModList Lumen::Scripting::FScriptingModule::OnListMods ( const Runtime::FBusRequestContext & /** InContext */,
                                                                            const FModEmptyQuery & /** InQuery */ ) noexcept
{
    return Mods.List();
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FModOperation>
Lumen::Scripting::FScriptingModule::OnNewMod ( const Runtime::FBusRequestContext & /** InContext */,
                                               const FModNewRequest &InRequest ) noexcept
{
    return Mods.New( InRequest.Name, InRequest.Language );
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FModOperation>
Lumen::Scripting::FScriptingModule::OnLoadMod ( const Runtime::FBusRequestContext & /** InContext */,
                                                const FModNameRequest &InRequest ) noexcept
{
    return Mods.Load( InRequest.Name );
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FModOperation>
Lumen::Scripting::FScriptingModule::OnUnloadMod ( const Runtime::FBusRequestContext & /** InContext */,
                                                  const FModNameRequest &InRequest ) noexcept
{
    return Mods.Unload( InRequest.Name );
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FModOperation>
Lumen::Scripting::FScriptingModule::OnReloadMod ( const Runtime::FBusRequestContext & /** InContext */,
                                                  const FModNameRequest &InRequest ) noexcept
{
    return Mods.Reload( InRequest.Name );
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FModDirectory>
Lumen::Scripting::FScriptingModule::OnGetModDirectory ( const Runtime::FBusRequestContext & /** InContext */,
                                                        const FModNameRequest &InRequest ) noexcept
{
    return Mods.GetDirectory( InRequest.Name );
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FAttachedMod>
Lumen::Scripting::FScriptingModule::OnAttachMod ( const Runtime::FBusRequestContext & /** InContext */,
                                                  const FModNameRequest &InRequest ) noexcept
{
    return Mods.GetAttachment().Attach( InRequest.Name );
}

/* */

Lumen::Script::TScriptResult<Lumen::Scripting::FAttachedMod>
Lumen::Scripting::FScriptingModule::OnDetachMod ( const Runtime::FBusRequestContext & /** InContext */,
                                                  const FModEmptyQuery & /** InQuery */ ) noexcept
{
    return Mods.GetAttachment().Detach();
}

/* */

Lumen::Script::TScriptResult<void>
Lumen::Scripting::FScriptingModule::OnGrantMod ( const Runtime::FBusRequestContext & /** InContext */,
                                                 const FModGrantRequest &InRequest ) noexcept
{
    return Mods.Grant( InRequest.Name, InRequest.Pattern );
}

/**
 * Registration
 */

LUMEN_REGISTER_ENGINE_PLUGIN( Lumen::Scripting::FScriptingModule )

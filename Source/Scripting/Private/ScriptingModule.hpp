/**
 * @file ScriptingModule.hpp
 * @brief The scripting provider: the language registry and the console view of the script API.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>

#include <Errors/RuntimeError.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Lua/LuaLanguage.hpp>

#include <Mods/ModConsoleCommands.hpp>
#include <Mods/ModManager.hpp>

#include <Repl/ReplConsoleCommands.hpp>
#include <Repl/ScriptRepl.hpp>

#include <ScriptConsoleCommands.hpp>
#include <ScriptLanguageCatalog.hpp>
#include <ScriptingConfig.hpp>

#include <Scripting/ModService.hpp>
#include <Scripting/ScriptingService.hpp>

#include <Services/EngineModuleService.hpp>
#include <Services/ServiceOwner.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @class FScriptingModule
     * @brief Keeps the registered languages and answers `Scripting.FindLanguage`.
     * @details It provides Lua, the language of the engine, and registers it like any other language: the mods, the
     *          console REPL and any other client build their contexts from the languages found here and an FScriptApi
     *          of their own, and never name Lua. It also runs the mod system:
     *          the mods installed on disk are loaded, reloaded when their files change, and driven from the console, which
     *          also runs script lines (`lua`, `run`) in the attached mod or in a context of its own.
     */
    class FScriptingModule final : public Runtime::FEngineModule
    {
    public:

        FScriptingModule ( Runtime::FEngineBus &InBus, const Runtime::FEngineConfig &InConfig ) noexcept;

        /** @brief Reads and writes the mods through InFileSystem, which must outlive the module. */
        FScriptingModule ( Runtime::FEngineBus &InBus,
                           const Runtime::FEngineConfig &InConfig,
                           Filesystem::IFileSystem &InFileSystem ) noexcept;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        [[nodiscard]] static FScriptingConfig ReadSettings ( const Runtime::FEngineConfig &InConfig,
                                                             FStringView InPlugin,
                                                             Runtime::TRuntimeResult<void> &OutStatus ) noexcept;

        [[nodiscard]] Runtime::TRuntimeResult<void>
        OnRegisterLanguage ( const Runtime::FBusRequestContext &InContext,
                             const FScriptLanguageRegistration &InRegistration ) noexcept;
        [[nodiscard]] FScriptLanguageResult OnFindLanguage ( const Runtime::FBusRequestContext &InContext,
                                                             const FScriptLanguageQuery &InQuery ) noexcept;
        void OnUnregisterOwner ( const FServiceOwnerRelease &InRelease ) noexcept;

        [[nodiscard]] FModExecuteResult OnExecuteInMod ( const Runtime::FBusRequestContext &InContext,
                                                         const FModExecuteRequest &InRequest ) noexcept;
        void OnFrameUpdate ( const Runtime::FBusFrameTick &InTick ) noexcept;
        void OnModuleAttached ( const FEngineModuleRef &InModule ) noexcept;
        void OnModuleDetached ( const FEngineModuleRef &InModule ) noexcept;
        void OnModuleAttachFailed ( const FEngineModuleFailure &InFailure ) noexcept;
        void OnModFailed ( const FModFailure &InFailure ) noexcept;

        Runtime::TRuntimeResult<void> ConfigStatus; /**< Declared before Settings, which reports into it. */
        FScriptingConfig Settings;
        FScriptLanguageCatalog Languages;
        Lua::FLuaLanguage LuaLanguage; /**< Registered under this module's name; the catalog only borrows it. */
        FModManager Mods;
        FScriptRepl Repl;
        FScriptConsoleCommands ConsoleCommands;
        FModConsoleCommands ModCommands;
        FReplConsoleCommands ReplCommands;
    };

} // namespace Scripting

} // namespace Lumen

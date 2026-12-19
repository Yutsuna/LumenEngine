/**
 * @file ScriptingModule.hpp
 * @brief The scripting, REPL and mod service provider.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>
#include <Engine/EnginePlugin.hpp>

#include <Errors/RuntimeError.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Lua/LuaLanguage.hpp>

#include <Mods/ModManager.hpp>

#include <Repl/ScriptRepl.hpp>

#include <ScriptContextFactory.hpp>
#include <ScriptLanguageCatalog.hpp>
#include <ScriptingConfig.hpp>

#include <Scripting/ModService.hpp>
#include <Scripting/ReplService.hpp>
#include <Scripting/ScriptingService.hpp>

#include <Services/ServiceOwner.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @class FScriptingModule
     * @brief Provides Lua, persistent REPL evaluation and the mod lifecycle API.
     */
    class FScriptingModule final : public Runtime::FEngineModule
    {
    public:

        FScriptingModule ( Runtime::FEngineBus &InBus, const Runtime::FEngineConfig &InConfig ) noexcept;

        /** @brief Reads and writes scripts through InFileSystem, which must outlive the module. */
        FScriptingModule ( Runtime::FEngineBus &InBus,
                           const Runtime::FEngineConfig &InConfig,
                           Filesystem::IFileSystem &InFileSystem ) noexcept;

    protected:

        [[nodiscard]] Runtime::TRuntimeResult<void> OnStartImpl () noexcept override;
        void OnStopImpl () noexcept override;

    private:

        [[nodiscard]] Runtime::TRuntimeResult<void>
        OnRegisterLanguage ( const Runtime::FBusRequestContext &InContext,
                             const FScriptLanguageRegistration &InRegistration ) noexcept;
        [[nodiscard]] FScriptLanguageResult OnFindLanguage ( const Runtime::FBusRequestContext &InContext,
                                                             const FScriptLanguageQuery &InQuery ) noexcept;
        void OnUnregisterOwner ( const FServiceOwnerRelease &InRelease ) noexcept;

        [[nodiscard]] FScriptExecuteResult OnExecute ( const Runtime::FBusRequestContext &InContext,
                                                       const FScriptExecuteRequest &InRequest ) noexcept;
        [[nodiscard]] FScriptExecuteResult OnRunFile ( const Runtime::FBusRequestContext &InContext,
                                                       const FScriptRunFileRequest &InRequest ) noexcept;
        [[nodiscard]] TVector<FString> OnComplete ( const Runtime::FBusRequestContext &InContext,
                                                    const FString &InText ) noexcept;
        [[nodiscard]] FScriptPrompt OnGetPrompt ( const Runtime::FBusRequestContext &InContext,
                                                  const FScriptEmptyQuery &InQuery ) noexcept;
        [[nodiscard]] FScriptLanguageList OnListLanguages ( const Runtime::FBusRequestContext &InContext,
                                                            const FScriptEmptyQuery &InQuery ) noexcept;

        [[nodiscard]] FModList OnListMods ( const Runtime::FBusRequestContext &InContext,
                                            const FModEmptyQuery &InQuery ) noexcept;
        [[nodiscard]] Script::TScriptResult<FModOperation> OnNewMod ( const Runtime::FBusRequestContext &InContext,
                                                                      const FModNewRequest &InRequest ) noexcept;
        [[nodiscard]] Script::TScriptResult<FModOperation> OnLoadMod ( const Runtime::FBusRequestContext &InContext,
                                                                       const FModNameRequest &InRequest ) noexcept;
        [[nodiscard]] Script::TScriptResult<FModOperation> OnUnloadMod ( const Runtime::FBusRequestContext &InContext,
                                                                         const FModNameRequest &InRequest ) noexcept;
        [[nodiscard]] Script::TScriptResult<FModOperation> OnReloadMod ( const Runtime::FBusRequestContext &InContext,
                                                                         const FModNameRequest &InRequest ) noexcept;
        [[nodiscard]] Script::TScriptResult<FModDirectory> OnGetModDirectory ( const Runtime::FBusRequestContext &InContext,
                                                                               const FModNameRequest &InRequest ) noexcept;
        [[nodiscard]] Script::TScriptResult<FAttachedMod> OnAttachMod ( const Runtime::FBusRequestContext &InContext,
                                                                        const FModNameRequest &InRequest ) noexcept;
        [[nodiscard]] Script::TScriptResult<FAttachedMod> OnDetachMod ( const Runtime::FBusRequestContext &InContext,
                                                                        const FModEmptyQuery &InQuery ) noexcept;
        [[nodiscard]] Script::TScriptResult<void> OnGrantMod ( const Runtime::FBusRequestContext &InContext,
                                                               const FModGrantRequest &InRequest ) noexcept;

        Runtime::TPluginSettings<FScriptingConfig> Settings;
        FScriptLanguageCatalog Languages;
        Lua::FLuaLanguage LuaLanguage;
        FScriptContextFactory Contexts;
        FModManager Mods;
        FScriptRepl Repl;
    };

} // namespace Scripting

} // namespace Lumen

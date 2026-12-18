/**
 * @file ScriptingModule.hpp
 * @brief The scripting provider: the language registry and the console view of the script API.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Engine/EngineConfig.hpp>
#include <Engine/EngineModule.hpp>

#include <Errors/RuntimeError.hpp>

#include <ScriptConsoleCommands.hpp>
#include <ScriptLanguageCatalog.hpp>
#include <ScriptingConfig.hpp>

#include <Scripting/ScriptingService.hpp>

#include <Services/ServiceOwner.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @class FScriptingModule
     * @brief Keeps the languages plugins registered and answers `Scripting.FindLanguage`.
     * @details It knows no language and no script: the mods, the console REPL and any other client build their
     *          contexts from the languages found here and an FScriptApi of their own.
     */
    class FScriptingModule final : public Runtime::FEngineModule
    {
    public:

        FScriptingModule ( Runtime::FEngineBus &InBus, const Runtime::FEngineConfig &InConfig ) noexcept;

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

        Runtime::TRuntimeResult<void> ConfigStatus; /**< Declared before Settings, which reports into it. */
        FScriptingConfig Settings;
        FScriptLanguageCatalog Languages;
        FScriptConsoleCommands ConsoleCommands;
    };

} // namespace Scripting

} // namespace Lumen

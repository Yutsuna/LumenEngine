/**
 * @file ScriptRepl.hpp
 * @brief Persistent script evaluation in the console context or in a mod.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Engine/EngineBus.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/UniquePtr.hpp>

#include <Mods/ModManager.hpp>

#include <ScriptContextFactory.hpp>

#include <Script/ScriptError.hpp>

#include <Scripting/ReplService.hpp>
#include <Scripting/ScriptApi.hpp>
#include <Scripting/ScriptLanguage.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @class FScriptRepl
     * @brief Evaluates chunks in the attached mod, a named mod, or the persistent console context.
     * @details The console context has access to the whole API and uses the configured language and budgets. All calls
     *          happen on the game thread.
     */
    class FScriptRepl final : public FNonCopyable
    {
    public:

        /** @brief Every reference must outlive the REPL. */
        FScriptRepl ( Runtime::FEngineBus &InBus,
                      Filesystem::IFileSystem &InFileSystem,
                      FScriptLanguageCatalog &InLanguages,
                      const FScriptContextFactory &InContexts,
                      FModManager &InMods,
                      FString InLanguage ) noexcept;

    public:

        /** @brief Runs a chunk in its named mod, the attached mod, or the console context. */
        [[nodiscard]] FScriptExecuteResult Run ( const FScriptExecuteRequest &InRequest ) noexcept;

        /** @brief Reads and runs a script file in the requested target. */
        [[nodiscard]] FScriptExecuteResult RunFile ( const FScriptRunFileRequest &InRequest ) noexcept;

        /** @brief Completes the API path at the end of InText. */
        [[nodiscard]] TVector<FString> Complete ( FStringView InText ) const noexcept;

        /** @brief The language of the current target. */
        [[nodiscard]] FString GetTargetLanguage () const noexcept;

        /** @brief The target's prompt: `lua>`, or `Rainbow:lua>` inside a mod. */
        [[nodiscard]] FString GetPrompt () const noexcept;

        /** @brief What the current target may use. */
        [[nodiscard]] TSharedPtr<const FScriptApi> GetTargetApi () const noexcept;

        /** @brief Destroys the console context and releases its registrations. */
        void Shutdown () noexcept;

    private:

        /** @brief The context of InMod, of the attached mod when InMod is empty, else the console's. */
        [[nodiscard]] Script::TScriptResult<IScriptContext *> FindTarget ( FStringView InMod ) noexcept;

        /** @brief The language of an explicitly named mod, else of the current target. */
        [[nodiscard]] Script::TScriptResult<FString> GetLanguage ( FStringView InMod ) const noexcept;

        [[nodiscard]] Script::TScriptResult<IScriptContext *> GetConsoleContext () noexcept;

        static constexpr UInt32 MaxDepth = 8U;

        Runtime::FEngineBus &Bus;
        Filesystem::IFileSystem &FileSystem;
        FScriptLanguageCatalog &Languages;
        const FScriptContextFactory &Contexts;
        FModManager &Mods;
        const FString Language;

        TSharedRef<FScriptApi> ConsoleApi;
        TUniquePtr<IScriptContext> ConsoleContext;
        UInt32 Depth = 0U;
    };

} // namespace Scripting

} // namespace Lumen

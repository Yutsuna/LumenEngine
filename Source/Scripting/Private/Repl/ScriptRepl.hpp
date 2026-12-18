/**
 * @file ScriptRepl.hpp
 * @brief Where the text typed at the console runs: the attached mod, else a context of the console's own.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Engine/EngineBus.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/UniquePtr.hpp>

#include <Mods/ModManager.hpp>

#include <ScriptContextFactory.hpp>

#include <Script/ScriptError.hpp>

#include <Scripting/ModService.hpp>
#include <Scripting/ScriptApi.hpp>
#include <Scripting/ScriptLanguage.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @class FScriptRepl
     * @brief The target of the console's script lines.
     * @details A line runs in the mod the console is attached to (`mod.attach`) while that mod runs, and otherwise in the
     *          console's own context: one environment of the configured language, created at the first line, allowed to
     *          call the whole API (it is the developer's), and kept until the engine stops so that what a line defined is
     *          there for the next one. It knows no language but the one named by the configuration. Game thread only.
     */
    class FScriptRepl final : public FNonCopyable
    {
    public:

        /**
         * @param InLanguage The language of the console's own context (`Lua`).
         * @details The references must outlive the target.
         */
        FScriptRepl ( Runtime::FEngineBus &InBus,
                      const FScriptContextFactory &InContexts,
                      FModManager &InMods,
                      FString InLanguage ) noexcept;

    public:

        /** @brief Runs the chunk of InRequest in its mod, the attached one when it names none, else in the console's context. */
        [[nodiscard]] FModExecuteResult Run ( const FModExecuteRequest &InRequest ) noexcept;

        /** @brief The language of the target: the attached mod's, else the console's. */
        [[nodiscard]] FString GetTargetLanguage () const noexcept;

        /** @brief The target's prompt: `lua>`, or `Rainbow:lua>` inside a mod. */
        [[nodiscard]] FString GetPrompt () const noexcept;

        /** @brief What the target may use: the attached mod's permitted API, else the whole of it. */
        [[nodiscard]] TSharedPtr<const FScriptApi> GetTargetApi () const noexcept;

        /** @brief Destroys the console's context: its subscriptions and what it registered end with it. */
        void Shutdown () noexcept;

    private:

        /** @brief The context of InMod, of the attached mod when InMod is empty, else the console's. */
        [[nodiscard]] Script::TScriptResult<IScriptContext *> FindTarget ( FStringView InMod ) noexcept;

        [[nodiscard]] Script::TScriptResult<IScriptContext *> GetConsoleContext () noexcept;

        const FScriptContextFactory &Contexts;
        FModManager &Mods;
        const FString Language;

        TSharedRef<FScriptApi> ConsoleApi;
        TUniquePtr<IScriptContext> ConsoleContext; /**< Null until the first line. */
    };

} // namespace Scripting

} // namespace Lumen

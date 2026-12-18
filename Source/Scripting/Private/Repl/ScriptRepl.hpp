/**
 * @file ScriptRepl.hpp
 * @brief Where the text typed at the console runs: the attached mod, else a context of the console's own.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>

#include <Engine/EngineBus.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/UniquePtr.hpp>

#include <Mods/ModManager.hpp>

#include <ScriptLanguageCatalog.hpp>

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
     * @struct FScriptReplSettings
     * @brief What the console's own context is made of.
     */
    struct FScriptReplSettings final
    {
        FString Language;            /**< The language of the console's context (`Lua`). */
        FString StdLibraryDirectory; /**< Offered to it as a search root when it exists. */
        UInt64 InstructionBudget = 0ULL;
        UInt64 MemoryBudgetBytes = 0ULL;
    };

    /**
     * @class FScriptRepl
     * @brief The target of the console's script lines.
     * @details A line runs in the mod the console is attached to (`mod.attach`) while that mod runs, and otherwise in the
     *          console's own context: one environment of the configured language, created at the first line, allowed to
     *          call the whole API (it is the developer's), and kept until the engine stops so that what a line defined is
     *          there for the next one. It knows no language but the one named by its settings. Game thread only.
     */
    class FScriptRepl final : public FNonCopyable
    {
    public:

        FScriptRepl ( Runtime::FEngineBus &InBus,
                      Filesystem::IFileSystem &InFileSystem,
                      FScriptLanguageCatalog &InLanguages,
                      FModManager &InMods,
                      FScriptReplSettings InSettings ) noexcept;

    public:

        /** @brief Runs the chunk of InRequest in its mod, the attached one when it names none, else in the console's context. */
        [[nodiscard]] FModExecuteResult Run ( const FModExecuteRequest &InRequest ) noexcept;

        /** @brief The language of the target: the attached mod's, else the console's. */
        [[nodiscard]] FString GetTargetLanguage () const noexcept;

        /** @brief The target's prompt: `lua>`, or `Rainbow:lua>` inside a mod. */
        [[nodiscard]] FString GetPrompt () const noexcept;

        /** @brief What the target may use: the attached mod's permitted API, else the whole of it. */
        [[nodiscard]] TSharedPtr<const FScriptApi> GetTargetApi () const noexcept;

        /** @brief Destroys the console's context: its subscriptions end with it. */
        void Shutdown () noexcept;

    private:

        [[nodiscard]] Script::TScriptResult<IScriptContext *> GetConsoleContext () noexcept;

        Runtime::FEngineBus &Bus;
        Filesystem::IFileSystem &FileSystem;
        FScriptLanguageCatalog &Languages;
        FModManager &Mods;
        const FScriptReplSettings Settings;

        TSharedRef<FScriptApi> ConsoleApi;
        TUniquePtr<IScriptContext> ConsoleContext; /**< Null until the first line. */
    };

} // namespace Scripting

} // namespace Lumen

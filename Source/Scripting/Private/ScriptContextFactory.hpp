/**
 * @file ScriptContextFactory.hpp
 * @brief What every script context of the engine is made of, whoever runs in it.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/UniquePtr.hpp>

#include <Script/ScriptError.hpp>

#include <Scripting/ScriptApi.hpp>
#include <Scripting/ScriptLanguage.hpp>

#include <ScriptLanguageCatalog.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @struct FScriptContextSettings
     * @brief What the contexts have in common, resolved by the provider.
     */
    struct FScriptContextSettings final
    {
        FString StdLibraryDirectory; /**< Offered to every context as its last search root, when it exists. */
        UInt64 InstructionBudget = 0ULL;
        UInt64 MemoryBudgetBytes = 0ULL;
    };

    /**
     * @struct FScriptContextPlan
     * @brief A context ready to be created, possibly later: a mod creates its own when its module starts.
     */
    struct FScriptContextPlan final
    {
        IScriptLanguage &Language; /**< Borrowed: its plugin outlives every context. */
        FScriptContextDesc Desc;
        TSharedRef<FScriptApi> Api;

        /** @brief Creates the context and gives it the API. */
        [[nodiscard]] Script::TScriptResult<TUniquePtr<IScriptContext>> Create () const noexcept;
    };

    /**
     * @class FScriptContextFactory
     * @brief Plans the contexts of the mods and of the console with the same library, filesystem and budgets.
     */
    class FScriptContextFactory final
    {
    public:

        /** @brief Both references must outlive the factory. */
        FScriptContextFactory ( Filesystem::IFileSystem &InFileSystem,
                                FScriptLanguageCatalog &InLanguages,
                                FScriptContextSettings InSettings ) noexcept;

        /**
         * @param InLanguage The name of the language, in any case; `Unavailable` when it is not registered.
         * @param InName The name of the context, in its diagnostics and its output.
         * @param InSearchRoots Where it loads further chunks from, before the standard library.
         * @param InApi What it may call, and on whose behalf.
         */
        [[nodiscard]] Script::TScriptResult<FScriptContextPlan> Plan ( FStringView InLanguage,
                                                                       FStringView InName,
                                                                       TVector<FString> InSearchRoots,
                                                                       TSharedRef<FScriptApi> InApi ) const noexcept;

    private:

        Filesystem::IFileSystem &FileSystem;
        FScriptLanguageCatalog &Languages;
        const FScriptContextSettings Settings;
    };

} // namespace Scripting

} // namespace Lumen

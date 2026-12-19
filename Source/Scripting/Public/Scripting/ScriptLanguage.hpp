/**
 * @file ScriptLanguage.hpp
 * @brief The seam between the engine and a scripting language: a language creates isolated contexts.
 * @details Nothing here knows a VM. A backend is a plugin that implements these two interfaces and registers its
 *          language with FScriptLanguageRegistrar.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Memory/SharedPtr.hpp>
#include <Memory/Span.hpp>
#include <Memory/UniquePtr.hpp>

#include <Script/ScriptError.hpp>
#include <Script/ScriptValue.hpp>

#include <Scripting/ScriptApi.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Function.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @struct FScriptContextDesc
     * @brief What a language needs to create one context.
     */
    struct FScriptContextDesc final
    {
        FString Name; /**< Diagnostics and chunk names: the mod, or `Console`. */

        /** Directories the context may load further chunks from; nothing outside them is reachable. */
        TVector<FString> SearchRoots;

        /** Where the chunks of SearchRoots are read from; null is the default (disk) filesystem. Must outlive the context. */
        Filesystem::IFileSystem *FileSystem = nullptr;

        /** Optional destination of the language's print output; empty keeps the language default. */
        TFunction<void( FStringView InText )> Output;

        UInt64 InstructionBudget = 0ULL; /**< Per call (Execute, CallHook, a callback); zero is unlimited. */
        USize MemoryBudgetBytes  = 0ULL; /**< Zero is unlimited. */
    };

    /**
     * @class IScriptContext
     * @brief One isolated script environment: one per mod, plus one for the console. Destroying it frees everything.
     * @details Game thread only. Failures are `Script::FScriptError`; exceeding a budget is `BudgetExceeded`.
     */
    class IScriptContext
    {
    public:

        virtual ~IScriptContext () noexcept = default;

        /** @brief Compiles and runs a chunk; the values it returns come back for an echo. */
        [[nodiscard]] virtual Script::TScriptResult<TVector<Script::FValue>> Execute ( FStringView InSource,
                                                                                       FStringView InChunkName ) noexcept = 0;

        /**
         * @brief Execute for what a person types at a prompt: a chunk that is an expression gives its value.
         * @details A language with expressions reads InSource as one when it is (`1 + 2` gives 3), and as statements
         *          otherwise; a syntax error is the one of the statements. A language without the distinction runs the chunk.
         */
        [[nodiscard]] virtual Script::TScriptResult<TVector<Script::FValue>> Evaluate ( FStringView InSource,
                                                                                        FStringView InChunkName ) noexcept = 0;

        /** @brief Whether the environment defines a function named InName (lifecycle hooks: OnLoad, OnUpdate...). */
        [[nodiscard]] virtual Bool HasHook ( FStringView InName ) const noexcept = 0;

        /** @brief Calls the function InName of the environment; `UnknownName` when it defines none. */
        [[nodiscard]] virtual Script::TScriptResult<Script::FValue>
        CallHook ( FStringView InName, TSpan<const Script::FValue> InArguments ) noexcept = 0;

        /**
         * @brief Exposes the API as the environment's `Lumen` root.
         * @details The context shares the API: its callbacks and subscriptions may outlive the caller's reference.
         */
        [[nodiscard]] virtual Script::TScriptResult<void> InstallApi ( TSharedRef<const FScriptApi> InApi ) noexcept = 0;
    };

    /**
     * @class IScriptLanguage
     * @brief A language backend, registered by its plugin and chosen by a mod's descriptor or a file extension.
     */
    class IScriptLanguage
    {
    public:

        virtual ~IScriptLanguage () noexcept = default;

        [[nodiscard]] virtual FStringView GetName () const noexcept = 0; /**< `Lua`. */

        /** @brief File extensions with their dot (`.lua`); unique across the registered languages. */
        [[nodiscard]] virtual TSpan<const FStringView> GetExtensions () const noexcept = 0;

        [[nodiscard]] virtual Script::TScriptResult<TUniquePtr<IScriptContext>>
        CreateContext ( const FScriptContextDesc &InDesc ) noexcept = 0;
    };

} // namespace Scripting

} // namespace Lumen

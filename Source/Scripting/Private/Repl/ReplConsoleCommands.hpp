/**
 * @file ReplConsoleCommands.hpp
 * @brief The console commands that run script: `lua` (a line, or the `lua>` mode) and `run` (a file).
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Console/ConsoleRegistrar.hpp>

#include <Errors/RuntimeError.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Repl/ScriptRepl.hpp>

#include <ScriptLanguageCatalog.hpp>

#include <Script/ScriptError.hpp>
#include <Script/ScriptValue.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Scripting
{

    /**
     * @struct FRunArguments
     * @brief Arguments of `run`.
     */
    struct FRunArguments final
    {
        FString File; /**< A script file; its extension must be one of the target's language. */
    };

    /**
     * @class FReplConsoleCommands
     * @brief `lua <text>` runs the text, `lua` alone enters the mode where each line is script, `run <file>` runs a file.
     * @details All three run in the target of FScriptRepl: the attached mod, else the console's own context. What a
     *          chunk returns is printed: nothing for none, the value for one, an array for several; an object shows as
     *          `<TypeName>`. Tab completes `Lumen.<Namespace>.<Function>` from the API the target may use.
     */
    class FReplConsoleCommands final
    {
    public:

        FReplConsoleCommands ( Filesystem::IFileSystem &InFileSystem,
                               FScriptLanguageCatalog &InLanguages,
                               FScriptRepl &InRepl ) noexcept;

        [[nodiscard]] Runtime::TRuntimeResult<void> Register ( Runtime::FConsoleRegistrar &InConsole ) noexcept;

    private:

        [[nodiscard]] Script::TScriptResult<Script::FValue> OnLua ( FStringView InText ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnRun ( const FRunArguments &InArguments ) noexcept;
        [[nodiscard]] FString OnPrompt () const noexcept;
        void OnComplete ( FStringView InText, TVector<FString> &OutCompletions ) const noexcept;

        Filesystem::IFileSystem &FileSystem;
        FScriptLanguageCatalog &Languages;
        FScriptRepl &Repl;
    };

} // namespace Scripting

} // namespace Lumen

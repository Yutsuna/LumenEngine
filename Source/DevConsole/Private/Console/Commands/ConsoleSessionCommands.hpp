/**
 * @file ConsoleSessionCommands.hpp
 * @brief `echo`, `clear`, `history` and `exec`: the console's own session.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Console/Commands/ConsoleNoArguments.hpp>
#include <Console/ConsoleHistory.hpp>
#include <Console/ConsoleInterpreter.hpp>
#include <Console/ConsoleRegistrar.hpp>

#include <Errors/RuntimeError.hpp>

#include <Filesystem/IFileSystem.hpp>

#include <Script/ScriptError.hpp>

#include <String/String.hpp>

#include <Templates/Function.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @struct FEchoArguments
     * @brief Arguments of `echo`.
     */
    struct FEchoArguments final
    {
        FString Text; /**< Quote it to keep its spaces. */
    };

    /**
     * @struct FExecArguments
     * @brief Arguments of `exec`.
     */
    struct FExecArguments final
    {
        FString File; /**< A text file of console lines; blank lines and lines starting with // or # are skipped. */
    };

    /**
     * @class FConsoleSessionCommands
     * @brief Registers `echo`, `clear`, `history` and `exec`.
     */
    class FConsoleSessionCommands final
    {
    public:

        /** @param InClearOutput Called by `clear`: empties what the console shows. */
        FConsoleSessionCommands ( FConsoleInterpreter &InInterpreter,
                                  const FConsoleHistory &InHistory,
                                  Filesystem::IFileSystem &InFileSystem,
                                  TFunction<void()> InClearOutput ) noexcept;

        [[nodiscard]] Runtime::TRuntimeResult<void> Register ( Runtime::FConsoleRegistrar &InConsole ) noexcept;

    private:

        [[nodiscard]] Script::TScriptResult<FString> OnEcho ( const FEchoArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnClear ( const FNoArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnHistory ( const FNoArguments &InArguments ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> OnExec ( const FExecArguments &InArguments ) noexcept;

        FConsoleInterpreter &Interpreter;
        const FConsoleHistory &History;
        Filesystem::IFileSystem &FileSystem;
        TFunction<void()> ClearOutput;
    };

} // namespace DevConsole

} // namespace Lumen

/**
 * @file ConsoleInterpreter.hpp
 * @brief Runs console lines against the registry.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Console/ConsoleRegistry.hpp>
#include <Console/ConsoleTokenizer.hpp>

#include <Script/ScriptError.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @struct FConsoleExecution
     * @brief What one line did: the answer of each statement that gave one, and the failure that ended it.
     */
    struct FConsoleExecution final
    {
        TVector<FString> Answers;
        TOptional<Script::FScriptError> Error; /**< The statements after the failing one did not run. */
    };

    /**
     * @class FConsoleInterpreter
     * @brief Executes lines of "name [arguments]" statements: a command runs, a variable reads or writes.
     * @details `Name` alone reads a variable or runs a command without arguments; `Name value` writes a
     *          variable (bound as command arguments are: 30, true, text, or a {...}/[...] literal). A
     *          cheat is refused unless the console allows cheats. Commands may execute lines themselves,
     *          up to a fixed nesting depth.
     *
     *          A RawLine command (a script chunk) takes the rest of the line as written, ';' and quotes included,
     *          so it must start the line. Typed alone it puts the interpreter in its **input mode**: every line is
     *          then the text of that command, until `.exit`, and the prompt is the one the command gives.
     */
    class FConsoleInterpreter final
    {
    public:

        FConsoleInterpreter ( FConsoleRegistry &InRegistry, Bool bInAllowCheats ) noexcept;

        [[nodiscard]] FConsoleExecution Execute ( FStringView InLine ) noexcept;

        /** @brief What the input line shows before the text: `>`, or the prompt of the command of the input mode. */
        [[nodiscard]] FString GetPrompt () noexcept;

        /**
         * @brief The lines InLine can become on Tab: command and variable names, the values of an enumerable variable, or what
         *        the command of the input mode (or a RawLine command starting the line) completes.
         */
        [[nodiscard]] TVector<FString> Complete ( FStringView InLine ) noexcept;

        /** @brief Whether a variable or command flagged InFlags can be used. */
        [[nodiscard]] Bool IsAllowed ( EConsoleFlags InFlags ) const noexcept;

        /** @brief "Name = value", the current value of InVariable. */
        [[nodiscard]] Script::TScriptResult<FString> ReadVariable ( FStringView InName,
                                                                    const FConsoleVariable &InVariable ) noexcept;

        /**
         * @brief Writes InVariable from InText, then reads it back as ReadVariable does.
         * @details As for command arguments, InText binds as a string first (numbers, booleans and
         *          enumerators coerce from it, and a string variable keeps its text); text starting
         *          with '{' or '[' is read again as a literal for structured variables.
         */
        [[nodiscard]] Script::TScriptResult<FString>
        WriteVariable ( FStringView InName, const FConsoleVariable &InVariable, FStringView InText ) noexcept;

    private:

        static constexpr UInt32 MaxDepth = 8U;

        /** @brief The RawLine command InLine starts with, and the text after its name; null when it starts with another. */
        [[nodiscard]] const FConsoleCommand *
        FindRawCommand ( FStringView InLine, FStringView &OutName, FStringView &OutText ) noexcept;

        /** @brief One line of the input mode: `.exit`, or the text of the mode's command. */
        [[nodiscard]] FConsoleExecution ExecuteInMode ( FStringView InLine ) noexcept;

        [[nodiscard]] Script::TScriptResult<FString>
        ExecuteRawCommand ( FStringView InName, const FConsoleCommand &InCommand, FStringView InText ) noexcept;
        [[nodiscard]] Script::TScriptResult<FString> ExecuteStatement ( const FConsoleStatement &InStatement ) noexcept;
        [[nodiscard]] Script::FScriptError MakeUnknownName ( FStringView InName ) noexcept;

        FConsoleRegistry &Registry;
        Bool bAllowCheats = false;
        UInt32 Depth      = 0U;
        FString ModeName; /**< The command the input mode sends its lines to; empty outside the mode. */
    };

} // namespace DevConsole

} // namespace Lumen

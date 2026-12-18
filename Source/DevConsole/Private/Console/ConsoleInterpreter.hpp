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
     */
    class FConsoleInterpreter final
    {
    public:

        FConsoleInterpreter ( FConsoleRegistry &InRegistry, Bool bInAllowCheats ) noexcept;

        [[nodiscard]] FConsoleExecution Execute ( FStringView InLine ) noexcept;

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

        [[nodiscard]] Script::TScriptResult<FString> ExecuteStatement ( const FConsoleStatement &InStatement ) noexcept;
        [[nodiscard]] Script::FScriptError MakeUnknownName ( FStringView InName ) noexcept;

        FConsoleRegistry &Registry;
        Bool bAllowCheats = false;
        UInt32 Depth      = 0U;
    };

} // namespace DevConsole

} // namespace Lumen

/**
 * @file ConsoleTokenizer.hpp
 * @brief Splits one console line into statements of tokens.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Script/ScriptError.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace DevConsole
{

    /** @brief The tokens of one statement: the command or variable name, then its arguments. */
    using FConsoleStatement = TVector<FString>;

    /**
     * @brief Splits a line into statements separated by ';' or a line break, each into blank separated tokens.
     * @details A token may be quoted ("a b", with \" \\ \n \t escapes; other escapes keep their backslash),
     *          and a token starting with '{' or '[' is taken verbatim up to its balanced close, so a JSON
     *          literal survives spaces, ';' and line breaks. Empty statements are dropped; an empty quoted token is kept.
     * @return InvalidArguments naming the column of an unterminated quote or literal.
     */
    [[nodiscard]] Script::TScriptResult<TVector<FConsoleStatement>> TokenizeConsoleLine ( FStringView InLine ) noexcept;

} // namespace DevConsole

} // namespace Lumen

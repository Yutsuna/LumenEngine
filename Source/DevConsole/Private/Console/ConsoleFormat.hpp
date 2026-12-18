/**
 * @file ConsoleFormat.hpp
 * @brief How the console prints a script value.
 */

#pragma once

#include <Memory/Span.hpp>

#include <Script/ScriptValue.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace DevConsole
{

    /**
     * @brief The text the console prints for InValue.
     * @details A string prints as itself, a scalar as its JSON form, an array or object as indented JSON
     *          (several lines). A node holding an object prints its type name between angle brackets.
     */
    [[nodiscard]] FString FormatConsoleValue ( const Script::FValue &InValue ) noexcept;

    /** @brief Appends one line to InOutText, separated from previous lines by a single '\n'. */
    void AppendConsoleLine ( FString &InOutText, FStringView InLine ) noexcept;

    /** @brief Joins InLines with a single '\n' between consecutive lines. */
    [[nodiscard]] FString JoinConsoleLines ( TSpan<const FString> InLines ) noexcept;

} // namespace DevConsole

} // namespace Lumen

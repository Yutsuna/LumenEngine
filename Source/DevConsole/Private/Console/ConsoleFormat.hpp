/**
 * @file ConsoleFormat.hpp
 * @brief How the console prints a script value.
 */

#pragma once

#include <Script/ScriptValue.hpp>

#include <String/String.hpp>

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

} // namespace DevConsole

} // namespace Lumen

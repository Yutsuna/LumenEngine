/**
 * @file ConsoleArguments.hpp
 * @brief The untyped half of console argument binding, compiled once.
 */

#pragma once

#include <RuntimeExport.hpp>

#include <Memory/Span.hpp>

#include <Script/ScriptError.hpp>
#include <Script/ScriptValue.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

namespace Runtime
{

    /**
     * @brief Turns command tokens into an object keyed by the spelling of InFields.
     * @details "Field=Value" binds by name (any case, "Field.Member=Value" for nested ones), the
     *          other tokens fill the remaining fields in order. Values stay String nodes. Unknown
     *          names and extra tokens are InvalidArguments.
     */
    [[nodiscard]] RUNTIME_EXPORT Script::TScriptResult<Script::FValue>
    MakeConsoleArgumentDocument ( TSpan<const FString> InTokens, TSpan<const FStringView> InFields ) noexcept;

    /** @brief TypeMismatch listing the accepted values after InMessage. */
    [[nodiscard]] RUNTIME_EXPORT Script::FScriptError MakeConsoleValueRefusal ( FString InMessage,
                                                                                TSpan<const FString> InAccepted ) noexcept;

} // namespace Runtime

} // namespace Lumen

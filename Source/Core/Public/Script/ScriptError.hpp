/**
 * @file ScriptError.hpp
 * @brief The interactive failure shared by the console and every script language.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <CoreExport.hpp>

#include <Parser/ParserError.hpp>

#include <String/String.hpp>

#include <Templates/Expected.hpp>

namespace Lumen
{

namespace Script
{

    /**
     * @enum EScriptErrorCode
     * @brief Stable category shared by the console and every script language.
     */
    enum class EScriptErrorCode : UInt8
    {
        UnknownName,
        InvalidArguments,
        TypeMismatch,
        ReadOnly,
        RequiresRestart,
        Rejected,
        Collision,
        Unavailable,
        PermissionDenied,
        BudgetExceeded,
        RuntimeError,
    };

    /**
     * @struct FScriptError
     * @brief Interactive failure: a category and a contextual message (path, topic, line).
     */
    struct FScriptError final
    {
        EScriptErrorCode Code = EScriptErrorCode::RuntimeError;
        FString Message;
    };

    template <typename TValue> using TScriptResult = TExpected<TValue, FScriptError>;

    /** @brief Marshaling failures keep the parser's path and message. */
    [[nodiscard]] CORE_EXPORT FScriptError ConvertError ( Lumen::Internal::TErrorTag<FScriptError> InTag,
                                                          const Parser::FParserError &InError ) noexcept;

} // namespace Script

} // namespace Lumen

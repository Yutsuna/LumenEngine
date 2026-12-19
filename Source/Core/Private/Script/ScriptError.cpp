/**
 * @file ScriptError.cpp
 * @brief Implementation of the script error conversions.
 */

#include <Script/ScriptError.hpp>

/**
 * Public
 */

Lumen::Script::FScriptError Lumen::Script::ConvertError ( Lumen::Internal::TErrorTag<FScriptError> LUMEN_UNUSED InTag,
                                                          const Parser::FParserError &InError ) noexcept
{
    const Bool bValueError = InError.Code == Parser::EParseErrorCode::TypeMismatch or
                             InError.Code == Parser::EParseErrorCode::OutOfRange or
                             InError.Code == Parser::EParseErrorCode::InvalidEnumerator;
    return FScriptError{
        .Code    = bValueError ? EScriptErrorCode::TypeMismatch : EScriptErrorCode::InvalidArguments,
        .Message = InError.ToString(),
    };
}

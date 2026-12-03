/**
 * @file RuntimeError.inl
 * @brief Inline implementation of Lumen Engine Runtime Errors
 */

#pragma once

#include <Errors/RuntimeError.hpp>

/**
 * Public
 */

constexpr Lumen::Int32 Lumen::Runtime::FRuntimeError::ToExitCode () const noexcept
{
    return static_cast<Int32>( Code );
}

/* */

constexpr Lumen::TUnexpected<Lumen::Runtime::FRuntimeError> Lumen::Runtime::RuntimeFailure (
    const ERuntimeStage InStage, const ERuntimeErrorCode InCode, const FStringView InMessage ) noexcept
{
    return MakeUnexpected<FRuntimeError>( { .Stage = InStage, .Code = InCode, .Message = InMessage } );
}

/**
 * @file RuntimeError.inl
 * @brief Inline implementation of Runtime errors.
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

inline Lumen::TUnexpected<Lumen::Runtime::FRuntimeError>
Lumen::Runtime::RuntimeFailure ( const ERuntimeStage InStage, const ERuntimeErrorCode InCode, FString InMessage ) noexcept
{
    return MakeUnexpected<FRuntimeError>( { .Stage = InStage, .Code = InCode, .Message = std::move( InMessage ) } );
}

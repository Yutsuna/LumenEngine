/**
 * @file LaunchError.inl
 * @brief Inline implementation of launch errors.
 */

#pragma once

#include <Launch/LaunchError.hpp>

/**
 * Public
 */

constexpr Lumen::Int32 Lumen::Launch::FLaunchError::ToExitCode () const noexcept
{
    return Code == ELaunchErrorCode::HelpRequested ? 0 : static_cast<Lumen::Int32>( Code );
}

/* */

inline Lumen::TUnexpected<Lumen::Launch::FLaunchError> Lumen::Launch::LaunchFailure ( const ELaunchErrorCode InCode,
                                                                                      FString InMessage ) noexcept
{
    return MakeUnexpected<FLaunchError>( { .Code = InCode, .Message = std::move( InMessage ) } );
}

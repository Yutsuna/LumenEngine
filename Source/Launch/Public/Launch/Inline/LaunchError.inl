/**
 * @file LaunchError.inl
 * @brief Inline implementation of FLaunchError.
 */

#pragma once

#include <Launch/LaunchError.hpp>

/**
 * Launch Error
 */

constexpr Lumen::Int32 Lumen::Launch::FLaunchError::ToExitCode () const noexcept
{
    return Code == ELaunchErrorCode::HelpRequested ? 0 : static_cast<Lumen::Int32>( Code );
}

static_assert( Lumen::Concepts::CTriviallyCopyable<Lumen::Launch::FLaunchError>,
               "FLaunchError travels by value through TExpected." );

/**
 * Launch Result
 */

constexpr Lumen::TUnexpected<Lumen::Launch::FLaunchError> Lumen::Launch::LaunchFailure ( const ELaunchErrorCode InCode,
                                                                                         const FStringView InMessage ) noexcept
{
    return MakeUnexpected<FLaunchError>( { .Code = InCode, .Message = InMessage } );
}

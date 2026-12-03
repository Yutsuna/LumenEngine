/**
 * @file ParserError.inl
 * @brief Inline implementation of FParseError::ToString().
 */

#pragma once

#include <Meta/Reflection.hpp>
#include <Parser/ParserError.hpp>

/**
 * Public
 */

inline Lumen::TUnexpected<Lumen::Parser::FParseError> Lumen::Parser::ParseFailure ( const EParseErrorCode InCode,
                                                                                    FString InMessage,
                                                                                    const FParseLocation InLocation,
                                                                                    FString InPath ) noexcept
{
    FParseError ParseError = {
        .Code     = InCode,
        .Message  = std::move( InMessage ),
        .Source   = {},
        .Path     = std::move( InPath ),
        .Location = InLocation,
    };

    return MakeUnexpected<FParseError>( std::move( ParseError ) );
}

/* */

template <typename TResult> constexpr Lumen::Bool Lumen::Parser::Failed ( const TResult &InResult ) noexcept
{
    return not static_cast<Bool>( InResult );
}

template <typename TResult> auto Lumen::Parser::ErrorOf ( const TResult &InResult )
{
    return InResult.Error();
}

template <typename TResult>
Lumen::TUnexpected<Lumen::Parser::FParseError> Lumen::Parser::ForwardFailure ( TResult &InResult ) noexcept
{
    return MakeUnexpected<FParseError>( std::move( InResult.Error() ) );
}

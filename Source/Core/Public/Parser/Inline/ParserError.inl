/**
 * @file ParserError.inl
 * @brief Inline implementation of FParserError::ToString().
 */

#pragma once

#include <Meta/Reflection.hpp>
#include <Parser/ParserError.hpp>

/**
 * Public
 */

inline Lumen::TUnexpected<Lumen::Parser::FParserError> Lumen::Parser::ParseFailure ( const EParseErrorCode InCode,
                                                                                     FString InMessage,
                                                                                     const FParserLocation InLocation,
                                                                                     FString InPath ) noexcept
{
    FParserError ParseError = {
        .Code     = InCode,
        .Message  = std::move( InMessage ),
        .Source   = {},
        .Path     = std::move( InPath ),
        .Location = InLocation,
    };

    return MakeUnexpected<FParserError>( std::move( ParseError ) );
}

/* */

inline Lumen::TUnexpected<Lumen::Parser::FParserError>
Lumen::Parser::MakeIoFailure ( FString InMessage, const FParserLocation InLocation, FString InPath ) noexcept
{
    return ParseFailure( EParseErrorCode::Io, std::move( InMessage ), InLocation, std::move( InPath ) );
}

/* */

inline Lumen::TUnexpected<Lumen::Parser::FParserError>
Lumen::Parser::MakeUnsupportedFormatFailure ( FString InMessage, const FParserLocation InLocation, FString InPath ) noexcept
{
    return ParseFailure( EParseErrorCode::UnsupportedFormat, std::move( InMessage ), InLocation, std::move( InPath ) );
}

/* */

inline Lumen::TUnexpected<Lumen::Parser::FParserError>
Lumen::Parser::MakeSyntaxError ( FString InMessage, const FParserLocation InLocation, FString InPath ) noexcept
{
    return ParseFailure( EParseErrorCode::SyntaxError, std::move( InMessage ), InLocation, std::move( InPath ) );
}

/* */

inline Lumen::TUnexpected<Lumen::Parser::FParserError>
Lumen::Parser::MakeDuplicateKeyFailure ( FString InMessage, const FParserLocation InLocation, FString InPath ) noexcept
{
    return ParseFailure( EParseErrorCode::DuplicateKey, std::move( InMessage ), InLocation, std::move( InPath ) );
}

/* */

inline Lumen::TUnexpected<Lumen::Parser::FParserError>
Lumen::Parser::MakeTypeMismatchFailure ( FString InMessage, const FParserLocation InLocation, FString InPath ) noexcept
{
    return ParseFailure( EParseErrorCode::TypeMismatch, std::move( InMessage ), InLocation, std::move( InPath ) );
}

/* */

inline Lumen::TUnexpected<Lumen::Parser::FParserError>
Lumen::Parser::MakeOutOfRangeFailure ( FString InMessage, const FParserLocation InLocation, FString InPath ) noexcept
{
    return ParseFailure( EParseErrorCode::OutOfRange, std::move( InMessage ), InLocation, std::move( InPath ) );
}

/* */

inline Lumen::TUnexpected<Lumen::Parser::FParserError>
Lumen::Parser::MakeInvalidEnumeratorFailure ( FString InMessage, const FParserLocation InLocation, FString InPath ) noexcept
{
    return ParseFailure( EParseErrorCode::InvalidEnumerator, std::move( InMessage ), InLocation, std::move( InPath ) );
}

/* */

inline Lumen::TUnexpected<Lumen::Parser::FParserError>
Lumen::Parser::MakeUnknownKeyFailure ( FString InMessage, const FParserLocation InLocation, FString InPath ) noexcept
{
    return ParseFailure( EParseErrorCode::UnknownKey, std::move( InMessage ), InLocation, std::move( InPath ) );
}

/* */

template <typename TResult>
Lumen::TUnexpected<Lumen::Parser::FParserError> Lumen::Parser::ForwardFailure ( TResult &InResult ) noexcept
{
    return MakeUnexpected<FParserError>( std::move( InResult ).Error() );
}

/* */

template <typename TResult> constexpr Lumen::Bool Lumen::Parser::Failed ( const TResult &InResult ) noexcept
{
    return not static_cast<Bool>( InResult );
}

/* */

template <typename TResult> auto Lumen::Parser::ErrorOf ( const TResult &InResult )
{
    return InResult.Error();
}

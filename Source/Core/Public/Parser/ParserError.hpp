/**
 * @file ParseError.hpp
 * @brief Error and result types shared by every reader and by the schema binder.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

#include <Templates/Expected.hpp>

namespace Lumen
{

namespace Parser
{

    /**
     * @enum EParseErrorCode
     * @brief Category of a parse failure.
     */
    enum class EParseErrorCode : UInt8
    {
        None = 0,
        Io,                /**< The source could not be read. */
        UnsupportedFormat, /**< No reader exists for this format / file extension. */
        SyntaxError,       /**< The text is not valid in its format. */
        DuplicateKey,      /**< A key appears twice in the same object. */
        TypeMismatch,      /**< A value has the wrong kind for its target field. */
        OutOfRange,        /**< A number does not fit its target type. */
        InvalidEnumerator, /**< A name is not an enumerator of the target enum. */
        UnknownKey,        /**< A key matches no field of the target object. */
    };

    /**
     * @struct FParseLocation
     * @brief Position in the source text.
     */
    struct FParseLocation
    {
        UInt32 Line   = 0; /**< 1-based. 0 = unknown / not applicable. */
        UInt32 Column = 0; /**< 1-based. 0 = unknown / not applicable. */
    };

    /**
     * @struct FParseError
     * @brief Full diagnostic of a parse failure.
     */
    struct FParseError
    {
        EParseErrorCode Code = EParseErrorCode::None;
        FString Message; /**< Human readable, without location. */
        FString Source;  /**< File name or "<command line>"; empty when unknown. */
        FString Path;    /**< Dotted path of the offending field, e.g. "WindowConfig.Title". */
        FParseLocation Location;

        /** @brief "config.yaml: TypeMismatch: expected integer, got 'abc' (at 'WindowConfig.PosX') [line 4, column 11]" */
        [[nodiscard]] FString ToString () const noexcept;
    };

    /** @brief Result type of every reader and of the binder. */
    template <typename TObjectType> using TParseResult = TExpected<TObjectType, FParseError>;

    /** @brief Builds the failure side of a TParseResult. */
    [[nodiscard]] inline TUnexpected<FParseError> ParseFailure ( const EParseErrorCode InCode,
                                                                 FString InMessage,
                                                                 const FParseLocation InLocation = {},
                                                                 FString InPath                  = {} ) noexcept;

    /** @brief True when the result holds an error. */
    template <typename TResult> [[nodiscard]] constexpr Bool Failed ( const TResult &InResult ) noexcept;

    /** @brief Copy of the error held by a failed result. */
    template <typename TResult> [[nodiscard]] auto ErrorOf ( const TResult &InResult );

    /** @brief Re-wraps the error of a failed TParseResult<X> as the failure of a TParseResult<Y>. */
    template <typename TResult> [[nodiscard]] TUnexpected<FParseError> ForwardFailure ( const TResult &InResult ) noexcept;

} // namespace Parser

} // namespace Lumen

#include "Inline/ParserError.inl"

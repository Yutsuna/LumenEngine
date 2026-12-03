/**
 * @file ResultMacros.inl
 * @brief Shared unwrap / propagation machinery for TOptional and TExpected
 * @note Included at the bottom of Optional.hpp and Expected.hpp; do not include directly.
 */

#pragma once

#include <Concepts/ConvertibleTo.hpp>
#include <Concepts/IsVoid.hpp>
#include <Core/CoreDefinitions.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Unexpected.hpp>

#include <type_traits>
#include <utility>

namespace Lumen
{

namespace Internal
{

    /** @brief Tag carrying the target error type; makes the target's namespace an associated namespace for ADL */
    template <class TargetErrorType> struct TErrorTag /** NOLINT(misc-use-internal-linkage) */
    {
    };

    /** @brief Stand-in for a successful void result */
    struct FExpectVoid final /** NOLINT(misc-use-internal-linkage) */
    {
    };

} // namespace Internal

/**
 * @brief Generic error conversion fallback: identity / implicit conversions.
 *
 * For cross-layer mappings, overload (non-template) this in the namespace of either error type;
 * it is found by ADL at the point of instantiation. Must stay in Lumen, not Lumen::Internal.
 */
template <class TargetErrorType, class SourceErrorType>
    requires Concepts::CConvertibleTo<SourceErrorType &&, TargetErrorType>
[[nodiscard]] constexpr decltype( auto ) ConvertError /** NOLINT(misc-use-internal-linkage) */ (
    Internal::TErrorTag<TargetErrorType> LUMEN_UNUSED InTag,
    SourceErrorType &&InError ) noexcept( std::is_nothrow_constructible_v<TargetErrorType, SourceErrorType> )
{
    return static_cast<TargetErrorType>( std::forward<SourceErrorType>( InError ) );
}

/** @brief Whether SourceErrorType can be converted into TargetErrorType (implicitly or via an ADL ConvertError overload) */
template <class SourceErrorType, class TargetErrorType>
concept CErrorConvertibleTo = requires( SourceErrorType &&InError ) {
    {
        ConvertError( Internal::TErrorTag<TargetErrorType>{}, std::forward<SourceErrorType>( InError ) )
    } -> Concepts::CConvertibleTo<TargetErrorType>;
};

namespace Internal
{

    /** @brief Anything testable for success: TOptional, TExpected, ... */
    template <class Result>
    concept CResultLike = requires( Result &&InResult ) {
        { static_cast<Bool>( InResult ) } -> Concepts::CConvertibleTo<Bool>;
    };

    /** @brief A result exposing a payload through operator* */
    template <class Result>
    concept CValueResultLike = CResultLike<Result> && requires( Result &&InResult ) {
        { *std::forward<Result>( InResult ) };
    };

    /** @brief A result exposing an error through Error() */
    template <class Result>
    concept CErrorResultLike = CResultLike<Result> && requires( Result &&InResult ) {
        { std::forward<Result>( InResult ).Error() };
    };

    /** @brief Extracts the payload, preserving value category; void results yield FExpectVoid */
    template <CResultLike Result>
    constexpr decltype( auto ) UnpackResult ( Result &&InResult ) /** NOLINT(misc-use-internal-linkage) */
    {
        if constexpr ( CValueResultLike<Result> )
        {
            if constexpr ( Concepts::CIsVoid<std::remove_cvref_t<decltype( *std::forward<Result>( InResult ) )>> )
            {
                return FExpectVoid{};
            }
            else
            {
                return *std::forward<Result>( InResult );
            }
        }
        else
        {
            return FExpectVoid{};
        }
    }

    /** @brief Move-only carrier returned by the failure path; implicitly convertible to any
     *  TExpected whose error type accepts the carried error. The target type is deduced from
     *  the enclosing return statement. */
    template <class ErrorType> class TErrorPropagation final /** NOLINT(misc-use-internal-linkage) */
    {
    public:

        constexpr explicit TErrorPropagation ( ErrorType &&InError ) noexcept( std::is_nothrow_move_constructible_v<ErrorType> )
            : UnexpectedError( std::move( InError ) )
        {
            /* */
        }

        constexpr explicit TErrorPropagation ( const ErrorType &InError ) noexcept(
            std::is_nothrow_copy_constructible_v<ErrorType> )
            : UnexpectedError( InError )
        {
            /* */
        }

        TErrorPropagation ( const TErrorPropagation & )           = delete;
        TErrorPropagation &operator=( const TErrorPropagation & ) = delete;

        template <class ValueType, class TargetErrorType>
            requires CErrorConvertibleTo<ErrorType, TargetErrorType>
        [[nodiscard]] constexpr operator TExpected<ValueType, TargetErrorType> () && noexcept(
            noexcept( ConvertError( TErrorTag<TargetErrorType>{}, std::move( UnexpectedError ) ) ) and
            noexcept( TExpected<ValueType, TargetErrorType>(
                FUnexpect{}, ConvertError( TErrorTag<TargetErrorType>{}, std::move( UnexpectedError ) ) ) ) )
        {
            return TExpected<ValueType, TargetErrorType>(
                FUnexpect{}, ConvertError( TErrorTag<TargetErrorType>{}, std::move( UnexpectedError ) ) );
        }

    private:

        ErrorType UnexpectedError;
    };

    template <class ErrorType>
    [[nodiscard]] constexpr TErrorPropagation<std::decay_t<ErrorType>> PropagateError /** NOLINT(misc-use-internal-linkage) */ (
        ErrorType &&InError ) noexcept( std::is_nothrow_constructible_v<std::decay_t<ErrorType>, ErrorType> )
    {
        return TErrorPropagation<std::decay_t<ErrorType>>( std::forward<ErrorType>( InError ) );
    }

    /** @brief Failure path of an error-carrying result */
    template <CErrorResultLike Result>
    [[nodiscard]] constexpr auto PropagateResultError /** NOLINT(misc-use-internal-linkage) */ ( Result &&InResult )
    {
        return PropagateError( std::forward<Result>( InResult ).Error() );
    }

    /** @brief Failure path of an optional: reuse its error if present, otherwise use the factory */
    template <CResultLike Optional, class ErrorFactory>
    [[nodiscard]] constexpr auto MakeOptionalFailure /** NOLINT(misc-use-internal-linkage) */ ( Optional &&InOptional,
                                                                                                ErrorFactory &&InFactory )
    {
        if constexpr ( CErrorResultLike<Optional> )
        {
            return PropagateResultError( std::forward<Optional>( InOptional ) );
        }
        else
        {
            return PropagateError( std::forward<ErrorFactory>( InFactory )() );
        }
    }

} // namespace Internal

} // namespace Lumen

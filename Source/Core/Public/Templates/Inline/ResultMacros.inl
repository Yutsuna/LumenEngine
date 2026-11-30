/**
 * @file ResultMacros.inl
 * @brief Macros for working with result types.
 */

#pragma once

#include <Concepts/ConvertibleTo.hpp>
#include <Concepts/IsVoid.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Unexpected.hpp>

namespace Lumen
{

namespace Internal
{

    template <class TargetErrorType> struct TErrorTag /** NOLINT(misc-use-internal-linkage) */
    {
    };

    struct FExpectVoid final /** NOLINT(misc-use-internal-linkage) */
    {
    };

    template <class Result>
    concept CResultLike = requires( Result &&InResult ) {
        { static_cast<bool>( InResult ) } -> Concepts::CConvertibleTo<bool>;
    };

    template <class Result>
    concept CValueResultLike = CResultLike<Result> && requires( Result &&InResult ) {
        { *std::forward<Result>( InResult ) };
    };

    template <class Result>
    concept CErrorResultLike = CResultLike<Result> && requires( Result &&InResult ) {
        { std::forward<Result>( InResult ).Error() };
    };

    template <CResultLike Result> constexpr decltype( auto ) UnpackResult ( Result &&InResult ) /** NOLINT(misc-use-internal-linkage) */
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

    /**
     * @brief Generic error conversion fallback: identity / implicit conversions.
     *
     * For cross-layer mappings, overload this non-template function in the namespace
     * of either error type so it can be found by ADL.
     */
    template <class TargetErrorType, class SourceErrorType>
        requires Concepts::CConvertibleTo<SourceErrorType &&, TargetErrorType>
    [[nodiscard]] constexpr decltype( auto )
    ConvertError  /** NOLINT(misc-use-internal-linkage) */( Internal::TErrorTag<TargetErrorType> LUMEN_UNUSED ErrorTag,
                   SourceErrorType &&InError ) noexcept( std::is_nothrow_constructible_v<TargetErrorType, SourceErrorType> )
    {
        return static_cast<TargetErrorType>( std::forward<SourceErrorType>( InError ) );
    }

    template <class SourceErrorType, class TargetErrorType>
    concept CErrorConvertibleTo = requires( SourceErrorType &&InError ) {
        {
            ConvertError( Internal::TErrorTag<TargetErrorType>{}, std::forward<SourceErrorType>( InError ) )
        } -> Concepts::CConvertibleTo<TargetErrorType>;
    };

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
    [[nodiscard]] constexpr TErrorPropagation<std::decay_t<ErrorType>>
    PropagateError ( ErrorType &&InError ) noexcept( std::is_nothrow_constructible_v<std::decay_t<ErrorType>, ErrorType> )
    {
        return TErrorPropagation<std::decay_t<ErrorType>>( std::forward<ErrorType>( InError ) );
    }

    template <CErrorResultLike Result> [[nodiscard]] constexpr auto PropagateResultError ( Result &&InResult )
    {
        return PropagateError( std::forward<Result>( InResult ).Error() );
    }

    template <CResultLike Optional, class ErrorFactory>
    [[nodiscard]] constexpr auto MakeOptionalFailure ( Optional &&InOptional, ErrorFactory &&InFactory )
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

}

}

#define LUMEN_DETAIL_CONCAT_IMPL( A, B ) A##B
#define LUMEN_DETAIL_CONCAT( A, B ) LUMEN_DETAIL_CONCAT_IMPL( A, B )

#if defined( __COUNTER__ )
    #define LUMEN_DETAIL_UNIQUE_NAME( Prefix ) LUMEN_DETAIL_CONCAT( Prefix, __COUNTER__ )
#else
    #define LUMEN_DETAIL_UNIQUE_NAME( Prefix ) LUMEN_DETAIL_CONCAT( Prefix, __LINE__ )
#endif

#define LUMEN_DETAIL_UNWRAP_RESULT_IMPL( UniqueName, Var, Expr, FailureExpr )                                                    \
    auto &&UniqueName = ( Expr );                                                                                                \
    if ( not static_cast<bool>( UniqueName ) ) [[unlikely]]                                                                      \
    {                                                                                                                            \
        return FailureExpr;                                                                                                      \
    }                                                                                                                            \
    [[maybe_unused]] auto &&Var = Lumen::Internal::UnpackResult( std::forward<decltype( UniqueName )>( UniqueName ) )

#define LUMEN_DETAIL_TRY_RESULT_IMPL( UniqueName, Expr, FailureExpr )                                                            \
    do                                                                                                                           \
    {                                                                                                                            \
        auto &&UniqueName = ( Expr );                                                                                            \
        if ( not static_cast<bool>( UniqueName ) ) [[unlikely]]                                                                  \
        {                                                                                                                        \
            return FailureExpr;                                                                                                  \
        }                                                                                                                        \
    } while ( false )

/**
 * @brief Unwraps a result-like value or propagates its error.
 *
 * Works with TExpected<T, E>.
 * Also works with result-like optionals carrying Error(), e.g. TOptional<E>.
 */
#define LUMEN_EXPECT( Var, Expr )                                                                                                \
    LUMEN_DETAIL_UNWRAP_RESULT_IMPL(                                                                                             \
        LUMEN_DETAIL_UNIQUE_NAME( _lumenExpected_ ), Var, Expr,                                                                  \
        Lumen::Internal::PropagateResultError( std::forward<decltype( LUMEN_DETAIL_UNIQUE_NAME( _lumenExpected_ ) )>(            \
            LUMEN_DETAIL_UNIQUE_NAME( _lumenExpected_ ) ) ) )

/**
 * @brief Evaluates a result-like expression and propagates its error on failure.
 */
#define LUMEN_TRY_EXPECT_ERROR( Expr )                                                                                           \
    LUMEN_DETAIL_TRY_RESULT_IMPL(                                                                                                \
        LUMEN_DETAIL_UNIQUE_NAME( _lumenTryExpected_ ), Expr,                                                                    \
        Lumen::Internal::PropagateResultError( std::forward<decltype( LUMEN_DETAIL_UNIQUE_NAME( _lumenTryExpected_ ) )>(         \
            LUMEN_DETAIL_UNIQUE_NAME( _lumenTryExpected_ ) ) ) )

/**
 * @brief Unwraps a result-like value or returns an explicitly provided error.
 */
#define LUMEN_EXPECT_AS( Var, Expr, Error )                                                                                      \
    LUMEN_DETAIL_UNWRAP_RESULT_IMPL( LUMEN_DETAIL_UNIQUE_NAME( _lumenExpectedAs_ ), Var, Expr,                                   \
                                     Lumen::Internal::PropagateError( Error ) )

/**
 * @brief Unwraps an optional value or returns an empty optional.
 */
#define LUMEN_OPTIONAL( Var, Expr ) LUMEN_DETAIL_UNWRAP_RESULT_IMPL( LUMEN_DETAIL_UNIQUE_NAME( _lumenOptional_ ), Var, Expr, {} )

/**
 * @brief Unwraps an optional value or returns the provided error as unexpected.
 *
 * Example:
 *   LUMEN_OPTIONAL_AS( Pipeline, Library.FindPipeline( "Display" ),
 *                      MakeRenderError( "Missing pipeline" ) );
 */
#define LUMEN_OPTIONAL_AS( Var, Expr, Error )                                                                                    \
    LUMEN_DETAIL_UNWRAP_RESULT_IMPL( LUMEN_DETAIL_UNIQUE_NAME( _lumenOptionalAs_ ), Var, Expr, Lumen::MakeUnexpected( Error ) )

/**
 * @brief Treats TOptional<Error> as an error channel.
 *
 * Has value => error.
 * Empty     => success.
 */
#define LUMEN_TRY_OPTIONAL_ERROR( Expr )                                                                                         \
    do                                                                                                                           \
    {                                                                                                                            \
        auto &&LUMEN_DETAIL_UNIQUE_NAME( _lumenOptionalError_ ) = ( Expr );                                                      \
        if ( static_cast<bool>( LUMEN_DETAIL_UNIQUE_NAME( _lumenOptionalError_ ) ) ) [[unlikely]]                                \
        {                                                                                                                        \
            return Lumen::MakeUnexpected( *std::forward<decltype( LUMEN_DETAIL_UNIQUE_NAME( _lumenOptionalError_ ) )>(           \
                LUMEN_DETAIL_UNIQUE_NAME( _lumenOptionalError_ ) ) );                                                            \
        }                                                                                                                        \
    } while ( false )

/**
 * @file Unexpected.hpp
 * @brief Definition of TUnexpected class
 */

#pragma once

#include <Core/CoreDefinitions.hpp>
#include <Core/CoreTypes.hpp>

#include <Concepts/ConstructibleFrom.hpp>

#include <type_traits>
#include <utility>

namespace Lumen
{

/**
 * @struct FUnexpect
 * @brief Wrapper to encapsulate explicit error
 */
struct FUnexpect
{
    constexpr explicit FUnexpect () = default;
};

inline constexpr FUnexpect Unexpect{};

/**
 * @class TUnexpected
 * @brief Wrapper to encapsulate explicit error
 */
template <class ErrorType> class TUnexpected
{

public:

    constexpr explicit TUnexpected ( const ErrorType &InError ) noexcept( std::is_nothrow_copy_constructible_v<ErrorType> )
        : Err( InError )
    {
        /** Empty */
    }

    constexpr explicit TUnexpected ( ErrorType &&InError ) noexcept( std::is_nothrow_move_constructible_v<ErrorType> )
        : Err( std::move( InError ) )
    {
        /** Empty */
    }

    template <class... Args>
        requires Concepts::CConstructibleFrom<ErrorType, Args...>
    constexpr explicit TUnexpected( std::in_place_t LUMEN_UNUSED InPlace,
                                    Args &&...InArgs ) noexcept( std::is_nothrow_constructible_v<ErrorType, Args...> )
        : Err( std::forward<Args>( InArgs )... )
    {
        /** Empty */
    }

    constexpr decltype( auto ) Error ( this auto &&Self ) noexcept
    {
        return std::forward<decltype( Self )>( Self ).Err;
    }

    constexpr decltype( auto ) Value ( this auto &&Self ) noexcept
    {
        return std::forward<decltype( Self )>( Self ).Err;
    }

private:

    ErrorType Err;
};

/** @brief Deduction guide for TUnexpected */
template <class ErrorType> TUnexpected( ErrorType ) noexcept -> TUnexpected<ErrorType>;

/** @brief Trait: whether a type is a TUnexpected specialization */
template <typename Type> inline constexpr Bool IsUnexpectedV                              = false;
template <typename ErrorType> inline constexpr Bool IsUnexpectedV<TUnexpected<ErrorType>> = true;

namespace Internal
{

/** @brief Stored error type for MakeUnexpected: the explicit ErrorType when given, otherwise the decayed argument type. */
template <class ErrorType, class ArgumentType>
using UnexpectedStoredErrorType = std::conditional_t<std::is_same_v<ErrorType, void>, std::decay_t<ArgumentType>,
                                                     std::decay_t<ErrorType>>;

} // namespace Internal

/**
 * @brief Helper function to create a TUnexpected
 */
template <class ErrorType = void, class ArgumentType = ErrorType>
[[nodiscard]] constexpr TUnexpected<Internal::UnexpectedStoredErrorType<ErrorType, ArgumentType>>
MakeUnexpected ( ArgumentType &&InError ) noexcept(
    std::is_nothrow_constructible_v<Internal::UnexpectedStoredErrorType<ErrorType, ArgumentType>, ArgumentType> )
{
    return TUnexpected<Internal::UnexpectedStoredErrorType<ErrorType, ArgumentType>>(
        std::forward<ArgumentType>( InError ) );
}

} // namespace Lumen

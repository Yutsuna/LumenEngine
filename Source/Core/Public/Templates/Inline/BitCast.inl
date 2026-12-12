/**
 * @file BitCast.inl
 * @brief Inline implementation of the BitCast template function.
 */

#pragma once

#include <Templates/BitCast.hpp>

#include <bit>

/**
 * Public
 */

template <typename TTo, typename TFrom>
    requires Lumen::Concepts::CTriviallyCopyable<TTo> and Lumen::Concepts::CTriviallyCopyable<TFrom> and
             ( sizeof( TTo ) == sizeof( TFrom ) )
constexpr TTo Lumen::BitCast ( const TFrom &InValue ) noexcept
{
    return std::bit_cast<TTo>( InValue );
}

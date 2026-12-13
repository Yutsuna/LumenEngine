/**
 * @file BitCast.inl
 * @brief Inline implementation of the BitCast template function.
 */

#pragma once

#include <Templates/Bit.hpp>

#include <bit>
#include <cstring>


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

/* */

template <typename Type> inline Lumen::Bool Lumen::BitwiseEqual ( const Type &InLeft, const Type &InRight ) noexcept
{
    return std::memcmp( &InLeft, &InRight, sizeof( Type ) ) == 0;
}

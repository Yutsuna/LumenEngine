/**
 * @file Bit.hpp
 * @brief Bitwise reinterpretation between trivially copyable types of equal size.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Concepts/TriviallyCopyable.hpp>

namespace Lumen
{

/**
 * @brief Reinterprets the object representation of InValue as a TTo, without any conversion.
 * @details Both types must be trivially copyable and exactly the same size. The bit pattern is preserved
 *          verbatim (negative zero and NaN payloads included); use Maths::CanonicalFloatBits when a
 *          floating-point key additionally needs -0 normalized to +0.
 */
template <typename TTo, typename TFrom>
    requires Concepts::CTriviallyCopyable<TTo> and Concepts::CTriviallyCopyable<TFrom> and ( sizeof( TTo ) == sizeof( TFrom ) )
[[nodiscard]] constexpr TTo BitCast ( const TFrom &InValue ) noexcept;

/**
 * @brief Compares two trivially copyable values bitwise for equality.
 * @details Both types must be trivially copyable and exactly the same size.
 */
template <typename Type> inline Bool BitwiseEqual ( const Type &InLeft, const Type &InRight ) noexcept;

} // namespace Lumen

#include "Inline/Bit.inl"

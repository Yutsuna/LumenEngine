/**
 * @file Hash.hpp
 * @brief Stable compile-time type hashing and content hashing helpers.
 */

#pragma once

#include "Core/CoreDefinitions.hpp"
#include <Core/CoreTypes.hpp>
#include <CoreExport.hpp>
#include <Memory/Span.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

/**
 * @namespace FHash
 * @brief Hash functions helpers.
 */
namespace FHash
{

    /**
     * @brief Computes a stable hash value for a given type.
     * @tparam TObjectType The type to compute the hash for.
     */
    template <class TObjectType> consteval UInt64 TypeHash () noexcept;

    /**
     * @brief Computes an FNV-1a hash over a byte range.
     * @param InBytes Bytes to hash.
     * @return Stable 64-bit hash.
     */
    [[nodiscard]] constexpr CORE_EXPORT UInt64 BytesHash ( TSpan<const Byte> InBytes ) noexcept;

    /**
     * @brief Hashes a string and mixes its length into the result.
     * @param InString String to hash.
     * @return Stable 64-bit hash.
     */
    [[nodiscard]] constexpr CORE_EXPORT UInt64 StringHash ( FStringView InString ) noexcept;

    /**
     * @brief Mixes a value into an existing hash; the operation is order-sensitive.
     * @param InSeed Existing hash.
     * @param InValue Value to mix in.
     * @return Combined hash.
     */
    [[nodiscard]] constexpr CORE_EXPORT UInt64 HashCombine ( UInt64 InSeed, UInt64 InValue ) noexcept;

    /**
     * @brief Mixes a 64-bit value into a hash.
     * @details Its role is to disperse the bits of an already calculated hash.
     * @param InValue Value to mix in.
     * @return Mixed hash value.
     */
    [[nodiscard]] CORE_EXPORT constexpr UInt64 Mix64 ( UInt64 InValue ) noexcept;

} // namespace FHash

} // namespace Lumen

#include "Inline/Hash.inl"

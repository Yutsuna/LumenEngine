/**
 * @file Span.hpp
 * @brief Span is a non-owning view of a contiguous sequence of objects.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Concepts/TriviallyCopyable.hpp>

#include <span>

namespace Lumen
{

template <typename ObjectType, USize ObjectSize = std::dynamic_extent> using TSpan = std::span<ObjectType, ObjectSize>;

/**
 * @brief Returns a read-only byte view over a contiguous span's object representation.
 * @details The view borrows the span storage: it stays valid only while the underlying objects
 *          outlive it and are not mutated through another alias. Intended for uploading whole
 *          packed arrays to a GPU buffer without an intermediate byte copy.
 * @param InSpan The span to view as bytes.
 * @return A byte span of size(InSpan) * sizeof(ObjectType) over the same storage.
 */
template <typename ObjectType>
    requires Concepts::CTriviallyCopyable<ObjectType>
[[nodiscard]] constexpr TSpan<const Byte> AsBytes ( TSpan<const ObjectType> InSpan ) noexcept;

/**
 * @brief Returns a read-only byte view over a contiguous array of objects.
 * @details The view borrows the storage: it stays valid only while the underlying objects
 *          outlive it and are not mutated through another alias.
 * @param InData Pointer to the first object; may be null when InCount is zero.
 * @param InCount Number of contiguous objects starting at InData.
 * @return A byte span of InCount * sizeof(ObjectType) over the same storage.
 */
template <typename ObjectType>
    requires Concepts::CTriviallyCopyable<ObjectType>
[[nodiscard]] constexpr TSpan<const Byte> AsBytes ( const ObjectType *InData, USize InCount ) noexcept;

/**
 * @brief Returns a mutable byte view over a contiguous span's object representation.
 * @details The view borrows the span storage: it stays valid only while the underlying objects
 *          outlive it and are not mutated through another alias.
 * @param InSpan The span to view as bytes.
 * @return A byte span of size(InSpan) * sizeof(ObjectType) over the same storage.
 */
template <typename ObjectType>
    requires Concepts::CTriviallyCopyable<ObjectType>
[[nodiscard]] constexpr TSpan<Byte> AsBytes ( TSpan<ObjectType> InSpan ) noexcept;

} // namespace Lumen

#include "Inline/Span.inl"
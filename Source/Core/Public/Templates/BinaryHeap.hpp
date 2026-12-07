/**
 * @file BinaryHeap.hpp
 * @brief Declaration of the binary heap priority container.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>
#include <Core/CoreTypes.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

#include <functional>

namespace Lumen
{

/**
 * @class TBinaryHeap
 * @brief Array-backed binary heap priority container.
 */
template <typename TValue, typename TCompare = std::less<>> class TBinaryHeap final
{
public:

    TBinaryHeap () noexcept = default;

    /** @brief Reserves storage for InCapacity elements without inserting any. */
    explicit TBinaryHeap ( const USize InCapacity ) noexcept;

    explicit TBinaryHeap ( TCompare InCompare ) noexcept;

public:

    /** @brief Inserts InValue and restores the heap property. */
    void Push ( TValue InValue ) noexcept;

    /** @brief Reserves storage for at least InCapacity elements. */
    void Reserve ( const USize InCapacity ) noexcept;

    /** @brief Discards every element while retaining the reserved storage. */
    void Clear () noexcept;

public:

    /** @brief Removes and returns the highest-priority element. Requires a non-empty heap. */
    [[nodiscard]] TValue Pop () noexcept;

    /** @return The highest-priority element, or an empty optional when the heap is empty. */
    [[nodiscard]] TOptional<TValue> TryPop () noexcept;

    /** @return The highest-priority element without removing it. Requires a non-empty heap. */
    [[nodiscard]] const TValue &Top () const noexcept;

    /** @return Pointer to the highest-priority element, or an empty optional when the heap is empty. */
    [[nodiscard]] TOptional<const TValue *> TryTop () const noexcept;

    [[nodiscard]] Bool IsEmpty () const noexcept;
    [[nodiscard]] USize GetSize () const noexcept;
    [[nodiscard]] USize GetCapacity () const noexcept;

private:

    void SiftUp ( USize InHole, TValue &&InValue ) noexcept;
    void SiftDown ( USize InHole, TValue &&InValue ) noexcept;

    TVector<TValue> Data;
    TCompare Compare = {};
};

} // namespace Lumen

#include "Inline/BinaryHeap.inl"

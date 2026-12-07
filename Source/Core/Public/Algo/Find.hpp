/**
 * @file Find.hpp
 * @brief Find algorithms over ranges.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Algo/RangeTraits.hpp>

#include <Templates/Optional.hpp>

#include <iterator>
#include <type_traits>

namespace Lumen
{

namespace Algo
{

    /**
     * Iterator
     */

    template <class TIterator, class TPredicate>
    [[nodiscard]] constexpr TIterator FindIf ( TIterator InFirst, TIterator InLast, TPredicate &&InPredicate );

    template <class TIterator, class TValue>
    [[nodiscard]] constexpr TIterator Find ( TIterator InFirst, TIterator InLast, const TValue &InValue );

    template <class TIterator, class TPredicate>
    [[nodiscard]] constexpr TIterator FindIfNot ( TIterator InFirst, TIterator InLast, TPredicate &&InPredicate );

    template <class TIterator, class TValue, class TComparator>
    [[nodiscard]] constexpr TIterator
    FindIfEqual ( TIterator InFirst, TIterator InLast, const TValue &InValue, TComparator &&InComparator );

    /**
     * TOptional<TIterator>
     */

    template <class TIterator, class TPredicate>
    [[nodiscard]] constexpr TOptional<TIterator> FindIfOrNone ( TIterator InFirst, TIterator InLast, TPredicate &&InPredicate );

    template <class TIterator, class TValue>
    [[nodiscard]] constexpr TOptional<TIterator> FindOrNone ( TIterator InFirst, TIterator InLast, const TValue &InValue );

    template <class TIterator, class TPredicate>
    [[nodiscard]] constexpr TOptional<TIterator>
    FindIfNotOrNone ( TIterator InFirst, TIterator InLast, TPredicate &&InPredicate );

    template <class TIterator, class TValue, class TComparator>
    [[nodiscard]] constexpr TOptional<TIterator>
    FindIfEqualOrNone ( TIterator InFirst, TIterator InLast, const TValue &InValue, TComparator &&InComparator );

    /**
     * TPtr
     */

    template <class TRangeType, class TPredicate>
        requires Internal::CPointerReturnRange<TRangeType>
    [[nodiscard]] constexpr Internal::TRangeElementPtr<TRangeType> FindIf ( TRangeType &&InRange, TPredicate &&InPredicate );

    template <class TRangeType, class TValue>
        requires Internal::CPointerReturnRange<TRangeType>
    [[nodiscard]] constexpr Internal::TRangeElementPtr<TRangeType> Find ( TRangeType &&InRange, const TValue &InValue );

    template <class TRangeType, class TPredicate>
        requires Internal::CPointerReturnRange<TRangeType>
    [[nodiscard]] constexpr Internal::TRangeElementPtr<TRangeType> FindIfNot ( TRangeType &&InRange, TPredicate &&InPredicate );

    /**
     * TOptional<Value>
     */

    template <class TRangeType, class TPredicate>
    [[nodiscard]] constexpr TOptional<Internal::TRangeElementValue<TRangeType>> FindIfOrNone ( TRangeType &&InRange,
                                                                                               TPredicate &&InPredicate );

    template <class TRangeType, class TValue>
    [[nodiscard]] constexpr TOptional<Internal::TRangeElementValue<TRangeType>> FindOrNone ( TRangeType &&InRange,
                                                                                             const TValue &InValue );

    template <class TRangeType, class TPredicate>
    [[nodiscard]] constexpr TOptional<Internal::TRangeElementValue<TRangeType>> FindIfNotOrNone ( TRangeType &&InRange,
                                                                                                  TPredicate &&InPredicate );

    /**
     * LowerBound / UpperBound over a sorted range
     *
     * The range must be sorted with respect to the comparator (ascending `operator<` by default).
     * Both algorithms perform O(log n) comparisons and never copy an element, so they are safe on
     * non-trivial element types as long as the comparator accepts the element type and the value type.
     */

    /**
     * @brief Returns the first iterator whose element is not less than InValue (`operator<`).
     * @return Iterator to the first element `>= InValue`, or InLast when every element is smaller.
     */
    template <class TIterator, class TValue>
        requires std::random_access_iterator<TIterator>
    [[nodiscard]] constexpr TIterator LowerBound ( TIterator InFirst, TIterator InLast, const TValue &InValue );

    /**
     * @brief Returns the first iterator whose element is not less than InValue for InComparator.
     * @return Iterator to the first element for which `InComparator(*it, InValue)` is false, or InLast.
     */
    template <class TIterator, class TValue, class TComparator>
        requires std::random_access_iterator<TIterator>
    [[nodiscard]] constexpr TIterator
    LowerBound ( TIterator InFirst, TIterator InLast, const TValue &InValue, TComparator &&InComparator );

    /**
     * @brief Returns the first iterator whose element is greater than InValue (`operator<`).
     * @return Iterator to the first element `> InValue`, or InLast when no element is greater.
     */
    template <class TIterator, class TValue>
        requires std::random_access_iterator<TIterator>
    [[nodiscard]] constexpr TIterator UpperBound ( TIterator InFirst, TIterator InLast, const TValue &InValue );

    /**
     * @brief Returns the first iterator whose element is greater than InValue for InComparator.
     * @return Iterator to the first element for which `InComparator(InValue, *it)` is true, or InLast.
     */
    template <class TIterator, class TValue, class TComparator>
        requires std::random_access_iterator<TIterator>
    [[nodiscard]] constexpr TIterator
    UpperBound ( TIterator InFirst, TIterator InLast, const TValue &InValue, TComparator &&InComparator );

    /**
     * @brief Returns the first iterator in the sorted range whose element is not less than InValue.
     * @return Iterator to the first element `>= InValue`, or End(InRange) when every element is smaller.
     */
    template <class TRangeType, class TValue>
        requires Concepts::CRandomAccessRange<TRangeType> and Concepts::CBorrowedRange<TRangeType>
    [[nodiscard]] constexpr Internal::TRangeIteratorT<TRangeType> LowerBound ( TRangeType &&InRange, const TValue &InValue );

    /**
     * @brief Returns the first iterator in the sorted range whose element is not less than InValue for InComparator.
     * @return Iterator to the first element for which `InComparator(*it, InValue)` is false, or End(InRange).
     * @note The range type must not itself be a random-access iterator: otherwise a `(First, Last, Value)`
     *       iterator call on a raw array would also match this `(Range, Value, Comparator)` overload.
     */
    template <class TRangeType, class TValue, class TComparator>
        requires( Concepts::CRandomAccessRange<TRangeType> and Concepts::CBorrowedRange<TRangeType> and
                  not std::random_access_iterator<std::decay_t<TRangeType>> )
    [[nodiscard]] constexpr Internal::TRangeIteratorT<TRangeType>
    LowerBound ( TRangeType &&InRange, const TValue &InValue, TComparator &&InComparator );

    /**
     * @brief Returns the first iterator in the sorted range whose element is greater than InValue.
     * @return Iterator to the first element `> InValue`, or End(InRange) when no element is greater.
     */
    template <class TRangeType, class TValue>
        requires Concepts::CRandomAccessRange<TRangeType> and Concepts::CBorrowedRange<TRangeType>
    [[nodiscard]] constexpr Internal::TRangeIteratorT<TRangeType> UpperBound ( TRangeType &&InRange, const TValue &InValue );

    /**
     * @brief Returns the first iterator in the sorted range whose element is greater than InValue for InComparator.
     * @return Iterator to the first element for which `InComparator(InValue, *it)` is true, or End(InRange).
     * @note The range type must not itself be a random-access iterator: otherwise a `(First, Last, Value)`
     *       iterator call on a raw array would also match this `(Range, Value, Comparator)` overload.
     */
    template <class TRangeType, class TValue, class TComparator>
        requires( Concepts::CRandomAccessRange<TRangeType> and Concepts::CBorrowedRange<TRangeType> and
                  not std::random_access_iterator<std::decay_t<TRangeType>> )
    [[nodiscard]] constexpr Internal::TRangeIteratorT<TRangeType>
    UpperBound ( TRangeType &&InRange, const TValue &InValue, TComparator &&InComparator );

} // namespace Algo

} // namespace Lumen

#include "Inline/Find.inl"

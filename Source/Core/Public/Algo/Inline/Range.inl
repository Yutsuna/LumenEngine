/**
 * @file Range.inl
 * @brief Inline implementation of range utilities.
 */

#pragma once

#include <Algo/Range.hpp>

/**
 * Public
 */

/* */

template <class TRangeType>
    requires Lumen::Algo::Internal::CArrayRange<TRangeType>
constexpr auto Lumen::Algo::Begin ( TRangeType &&InRange ) noexcept
{
    return InRange + 0;
}

/* */

template <class TRangeType>
    requires Lumen::Algo::Internal::CMemberBeginRange<TRangeType>
constexpr decltype( auto ) Lumen::Algo::Begin ( TRangeType &&InRange ) noexcept( noexcept( InRange.begin() ) )
{
    return InRange.begin();
}

/* */

template <class TRangeType>
    requires Lumen::Algo::Internal::CAdlBeginRange<TRangeType>
constexpr decltype( auto ) Lumen::Algo::Begin ( TRangeType &&InRange ) noexcept( noexcept( begin( InRange ) ) )
{
    return begin( InRange );
}

/* */

template <class TRangeType>
    requires Lumen::Algo::Internal::CArrayRange<TRangeType>
constexpr auto Lumen::Algo::End ( TRangeType &&InRange ) noexcept
{
    return InRange + std::extent_v<std::remove_reference_t<TRangeType>>;
}

/* */

template <class TRangeType>
    requires Lumen::Algo::Internal::CMemberEndRange<TRangeType>
constexpr decltype( auto ) Lumen::Algo::End ( TRangeType &&InRange ) noexcept( noexcept( InRange.end() ) )
{
    return InRange.end();
}

/* */

template <class TRangeType>
    requires Lumen::Algo::Internal::CAdlEndRange<TRangeType>
constexpr decltype( auto ) Lumen::Algo::End ( TRangeType &&InRange ) noexcept( noexcept( end( InRange ) ) )
{
    return end( InRange );
}

/* */

template <class TIterator>
    requires Lumen::Algo::Internal::CAdlIterMove<TIterator>
constexpr decltype( auto )
Lumen::Algo::IterMove ( TIterator &&InIterator ) noexcept( noexcept( iter_move( std::forward<TIterator>( InIterator ) ) ) )
{
    return iter_move( std::forward<TIterator>( InIterator ) );
}

/* */

template <class TIterator>
    requires( not Lumen::Algo::Internal::CAdlIterMove<TIterator> )
constexpr decltype( auto )
Lumen::Algo::IterMove ( TIterator &&InIterator ) noexcept( noexcept( *std::forward<TIterator>( InIterator ) ) )
{
    if constexpr ( std::is_lvalue_reference_v<decltype( *std::forward<TIterator>( InIterator ) )> )
    {
        return std::move( *std::forward<TIterator>( InIterator ) );
    }
    else
    {
        return *std::forward<TIterator>( InIterator );
    }
}

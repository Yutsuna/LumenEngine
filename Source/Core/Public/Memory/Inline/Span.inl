/**
 * @file Span.inl
 * @brief Inline implementation of the AsBytes span views declared in Span.hpp.
 */

#pragma once

#include <Concepts/TriviallyCopyable.hpp>
#include <Memory/Span.hpp>

/**
 * Public
 */

template <typename ObjectType>
    requires Lumen::Concepts::CTriviallyCopyable<ObjectType>
[[nodiscard]] constexpr Lumen::TSpan<const Lumen::Byte> Lumen::AsBytes ( Lumen::TSpan<const ObjectType> InSpan ) noexcept
{
    return { reinterpret_cast<const Lumen::Byte *>( InSpan.data() ), InSpan.size() * sizeof( ObjectType ) };
}

/* */

template <typename ObjectType>
    requires Lumen::Concepts::CTriviallyCopyable<ObjectType>
[[nodiscard]] constexpr Lumen::TSpan<const Lumen::Byte> Lumen::AsBytes ( const ObjectType *InData,
                                                                         const Lumen::USize InCount ) noexcept
{
    return { reinterpret_cast<const Lumen::Byte *>( InData ), InCount * sizeof( ObjectType ) };
}

/* */

template <typename ObjectType>
    requires Lumen::Concepts::CTriviallyCopyable<ObjectType>
[[nodiscard]] constexpr Lumen::TSpan<Lumen::Byte> Lumen::AsBytes ( Lumen::TSpan<ObjectType> InSpan ) noexcept
{
    return { reinterpret_cast<Lumen::Byte *>( InSpan.data() ), InSpan.size() * sizeof( ObjectType ) };
}

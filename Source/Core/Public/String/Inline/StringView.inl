/**
 * @file StringView.inl
 * @brief Inline implementation of Lumen::FStringView
 */

#pragma once

#include <string/StringView.hpp>

/**
 * Public
 */

inline Lumen::USize Lumen::FStringViewHash::operator()( const Lumen::FStringView InName ) const noexcept
{
    return std::hash<Lumen::FStringView>{}( InName );
}

/* */

inline Lumen::USize Lumen::FStringViewHash::operator()( const Lumen::FString &InName ) const noexcept
{
    return std::hash<Lumen::FStringView>{}( Lumen::FStringView{ InName } );
}

/**
 * @file ParserTOML.inl
 * @brief Inline TOML convenience implementation.
 */

#pragma once

#include <Parser/ParserTOML.hpp>

/**
 * Public
 */

template <typename TValue> Lumen::FString Lumen::Parser::ToTOML ( const TValue &InValue )
{
    return WriteTOML( Serialize( InValue ) );
}

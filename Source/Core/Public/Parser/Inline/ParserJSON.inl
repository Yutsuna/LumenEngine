/**
 * @file ParserJSON.inl
 * @brief Inline JSON convenience implementation.
 */

#pragma once

#include <Parser/ParserJSON.hpp>

/**
 * Public
 */

template <typename TValue> Lumen::FString Lumen::Parser::ToJSON ( const TValue &InValue, const FJSONOptions &InOptions )
{
    return WriteJSON( Serialize( InValue ), InOptions );
}

/**
 * @file ParserYAML.inl
 * @brief Inline YAML convenience implementation.
 */

#pragma once

#include <Parser/ParserYAML.hpp>

/**
 * Public
 */

template <typename TValue> Lumen::FString Lumen::Parser::ToYAML ( const TValue &InValue, const USize InIndentSize )
{
    return WriteYAML( Serialize( InValue ), InIndentSize );
}

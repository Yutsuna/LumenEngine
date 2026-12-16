/**
 * @file ParserArena.inl
 * @brief FParserArena inline implementation.
 */

#pragma once

#include <Parser/ParserArena.hpp>

/**
 * Public
 */

template <typename TValue> TValue &Lumen::Parser::FParserArena::Emplace () noexcept
{
    TUniquePtr<TBlock<TValue>> Block = MakeUnique<TBlock<TValue>>();
    TValue &Value                    = Block->Value;
    Blocks.push_back( std::move( Block ) );
    return Value;
}

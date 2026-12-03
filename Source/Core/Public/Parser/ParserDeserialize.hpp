/**
 * @file ParserDeserialize.hpp
 * @brief Deserialization of C++ objects to a parsed FParserValue tree.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Meta/EnumLookup.hpp>
#include <Meta/Reflection.hpp>

#include <Parser/ParserError.hpp>
#include <Parser/ParserValue.hpp>

namespace Lumen
{

namespace Parser
{

    /**
     * @struct FDeserializeOptions
     * @brief Knobs of Deserialize.
     */
    struct FDeserializeOptions
    {
        /** @brief Accept keys that match no field instead of failing (typos are then silently ignored). */
        Bool bAllowUnknownKeys = false;

        /** @brief Keys and Enumerators are matched case-insensitively. */
        Bool bNoCaseSensitive = true;
    };

    /**
     * @brief Fills OutTarget from InNode, using static reflection as the schema.
     */
    template <typename TTarget>
    [[nodiscard]] TParseResult<void>
    Deserialize ( const FParserValue &InNode, TTarget &OutTarget, const FDeserializeOptions &InOptions = {} ) noexcept;

} // namespace Parser

} // namespace Lumen

#include "Inline/ParserDeserialize.inl"

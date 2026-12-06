/**
 * @file ParserJSON.hpp
 * @brief JSON reader/writer over FParserValue, plus object-level convenience.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <CoreExport.hpp>

#include <Parser/ParserDeserialize.hpp>
#include <Parser/ParserError.hpp>
#include <Parser/ParserSerialize.hpp>
#include <Parser/ParserValue.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

namespace Parser
{

    /** @brief Options for WriteJSON / ToJSON (moved here from Meta with SerializeToJSON's removal). */
    struct FJSONOptions
    {
        /** @brief Emit newlines + indentation instead of a compact single line. */
        Bool bPretty = true;

        /** @brief Number of spaces per indentation level (pretty mode only). */
        USize IndentSize = 4;
    };

    /**
     * @brief Full JSON (RFC 8259): escapes incl. \uXXXX surrogate pairs, exact sign+magnitude
     *        integers, duplicate keys rejected, nesting capped at 128, UTF-8 BOM stripped.
     */
    [[nodiscard]] CORE_EXPORT TParseResult<FParserValue> ReadJSON ( FStringView InText );

    /** @brief Writes a DOM as JSON. Non-finite floats become null (JSON has no inf/nan). */
    [[nodiscard]] CORE_EXPORT FString WriteJSON ( const FParserValue &InValue, const FJSONOptions &InOptions = {} );

    /** @brief Serialize any reflected value then write it as JSON. Replaces Meta::SerializeToJSON. */
    template <typename TValue> [[nodiscard]] FString ToJSON ( const TValue &InValue, const FJSONOptions &InOptions = {} );

} // namespace Parser

} // namespace Lumen

#include "Inline/ParserJSON.inl"

/**
 * @file ParserTOML.hpp
 * @brief TOML reader/writer over FParserValue (configuration subset).
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <CoreExport.hpp>

#include <Parser/ParserError.hpp>
#include <Parser/ParserSerialize.hpp>
#include <Parser/ParserValue.hpp>

#include <String/String.hpp>
#include <String/StringView.hpp>

namespace Lumen
{

namespace Parser
{

    /**
     * @brief TOML configuration subset: tables, dotted/quoted keys, basic & literal strings,
     *        integers (dec/hex/oct/bin, underscores, leading +), floats (incl. inf/nan),
     *        booleans, multi-line arrays, inline tables, comments, UTF-8 BOM stripped.
     *        Not supported: datetimes, arrays of tables ([[...]]), multi-line strings.
     */
    [[nodiscard]] CORE_EXPORT TParseResult<FParserValue> ReadTOML ( FStringView InText );

    /**
     * @brief Writes a DOM as TOML: scalars/arrays first, then [Table] sections.
     *        Null members are omitted (TOML has no null); objects inside arrays become inline tables.
     */
    [[nodiscard]] CORE_EXPORT FString WriteTOML ( const FParserValue &InValue );

    /** @brief Serialize any reflected value then write it as TOML. */
    template <typename TValue> [[nodiscard]] FString ToTOML ( const TValue &InValue );

} // namespace Parser

} // namespace Lumen

#include "Inline/ParserTOML.inl"

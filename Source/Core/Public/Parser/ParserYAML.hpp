/**
 * @file ParserYAML.hpp
 * @brief YAML reader/writer over FParserValue (configuration subset).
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
     * @brief YAML 1.2 configuration subset: block mappings & sequences (indentation),
     *        compact "- Key: Value" items, flow collections [..]/{..}, plain scalars
     *        (null/~/bool/int/hex/float/.inf/.nan), single & double quotes, comments,
     *        leading "---", UTF-8 BOM stripped.
     *        Not supported: anchors/aliases/tags, block scalars (|, >), multi-document
     *        streams, tabs in indentation.
     */
    [[nodiscard]] CORE_EXPORT TParseResult<FParserValue> ReadYAML ( FStringView InText );

    /** @brief Writes a DOM as block-style YAML; strings are quoted only when needed to preserve type. */
    [[nodiscard]] CORE_EXPORT FString WriteYAML ( const FParserValue &InValue, USize InIndentSize = 2 );

    /** @brief Serialize any reflected value then write it as YAML. */
    template <typename TValue> [[nodiscard]] FString ToYAML ( const TValue &InValue, USize InIndentSize = 2 );

} // namespace Parser

} // namespace Lumen

#include "Inline/ParserYAML.inl"

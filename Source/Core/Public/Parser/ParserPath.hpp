/**
 * @file ParserPath.hpp
 * @brief Dotted paths ("Section.Field") and "Key=Value" assignments over a FParserValue tree.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <CoreExport.hpp>

#include <Memory/Span.hpp>

#include <Parser/ParserError.hpp>
#include <Parser/ParserValue.hpp>

#include <String/StringView.hpp>

namespace Lumen
{

namespace Parser
{

    /**
     * @brief Finds the node at a dotted path ("RenderingConfig.MaxFrameRate"); keys match exactly.
     * @return nullptr when absent, when a segment is empty or when the path crosses a non-object.
     */
    [[nodiscard]] CORE_EXPORT const FParserValue *FindPath ( const FParserValue &InRoot, FStringView InDottedPath ) noexcept;

    /**
     * @brief Assigns InValue at the dotted path, creating intermediate objects as needed (last one wins).
     * @details Fails with SyntaxError on an empty segment and TypeMismatch when the path crosses a
     *          non-object; InOutRoot is left untouched on failure.
     */
    [[nodiscard]] CORE_EXPORT TParseResult<void>
    AssignPath ( FParserValue &InOutRoot, FStringView InDottedPath, FParserValue InValue ) noexcept;

    /**
     * @brief Builds an object DOM from "Key=Value" / "Section.Key=Value" tokens; a bare "Key" means "true".
     *        Values stay String nodes: Deserialize coerces them with FDeserializeOptions::bCoerceStrings.
     */
    [[nodiscard]] CORE_EXPORT TParseResult<FParserValue> ReadAssignments ( TSpan<const FStringView> InTokens ) noexcept;

} // namespace Parser

} // namespace Lumen

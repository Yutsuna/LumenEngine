/**
 * @file ParserSerialize.hpp
 * @brief Serialization of C++ objects to a parsed FParserValue tree.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Meta/Reflection.hpp>

#include <Parser/ParserBinding.hpp>
#include <Parser/ParserValue.hpp>

namespace Lumen
{

namespace Parser
{

    namespace Internal
    {
        /** @brief Integral -> Integer node, sign + magnitude (exact for Int64_MIN..UInt64_MAX). */
        template <typename TValue> [[nodiscard]] FParserValue SerializeIntegral ( TValue InValue );
    } // namespace Internal

    /**
     * @brief Converts any supported value to a FParserValue tree, using static reflection as the schema.
     * @details Mirror of Deserialize: Bool -> Bool, integrals -> Integer (sign + magnitude),
     *          floats -> Float (NaN/Inf preserved; writers decide their lossy mapping),
     *          enums -> String enumerator name (Integer fallback for flag combinations),
     *          strings -> String, source_location -> "file:line", ranges -> Array,
     *          TOptional/monostate -> Null when empty, variant -> { "Type", "Value" },
     *          reflected aggregates -> Object in declaration order ("Loc" skipped by Meta).
     *          A TParserBinding specialization takes precedence; an FParserValue is returned as is.
     */
    template <typename TValue> [[nodiscard]] FParserValue Serialize ( const TValue &InValue );

} // namespace Parser

} // namespace Lumen

#include "Inline/ParserSerialize.inl"

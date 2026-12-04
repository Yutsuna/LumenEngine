/**
 * @file YAMLWriter.hpp
 * @brief YAML writer definition.
 */

#pragma once

#include <Parser/ParserValue.hpp>

namespace Lumen
{

namespace Parser
{

    /**
     * @class FYAMLWriter
     * @brief Writes YAML values to a string.
     */
    class FYAMLWriter
    {
    public:

        /** @brief Writes a YAML value to the output string. */
        static void WriteValue ( FString &Out, const FParserValue &InValue, const USize InIndentSize );
    };

} // namespace Parser

} // namespace Lumen

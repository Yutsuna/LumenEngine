/**
 * @file JSONWriter.hpp
 * @brief JSON writer definition.
 */

#pragma once

#include <Parser/ParserJSON.hpp>

namespace Lumen
{

namespace Parser
{

    /**
     * @class FJSONWriter
     * @brief Writes JSON values to a string.
     */
    class FJSONWriter
    {
    public:

        /** @brief Writes a break (newline and indent) to the output string. */
        static void WriteBreak ( FString &Out, const FJSONOptions &InOptions, const USize Depth );

        /** @brief Writes a scalar value to the output string. */
        static void WriteScalar ( FString &Out, const FParserValue &InValue );

        /** @brief Writes a value to the output string. */
        static void WriteValue ( FString &Out, const FParserValue &InValue, const FJSONOptions &InOptions, const USize Depth );
    };

} // namespace Parser

} // namespace Lumen

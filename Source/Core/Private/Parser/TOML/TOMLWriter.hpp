/**
 * @file TOMLWriter.hpp
 * @brief TOML writer definition.
 */

#pragma once

#include <Parser/ParserValue.hpp>

namespace Lumen
{

namespace Parser
{

    /**
     * @class FTOMLWriter
     * @brief Writes TOML values to a string.
     */
    class FTOMLWriter
    {
    public:

        /** @brief Writes a TOML value to the output string. */
        static void WriteValue ( FString &Out, const FParserValue &InValue );
    };

} // namespace Parser

} // namespace Lumen

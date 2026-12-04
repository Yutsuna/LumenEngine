/**
 * @file JSONReader.hpp
 * @brief JSON reader definition.
 */

#pragma once

#include <Parser/ParserError.hpp>
#include <Parser/ParserScanner.hpp>
#include <Parser/ParserValue.hpp>

namespace Lumen
{

namespace Parser
{

    /**
     * @class FJSONReader
     * @brief JSON reader for parsing JSON text into a parser value.
     */
    class FJSONReader
    {
    public:

        /** @brief Constructs a JSON reader with the given text to parse. */
        explicit FJSONReader ( const Lumen::FStringView InText );

        /** @brief Parses the JSON text into a parser value. */
        Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Parse ();

    private:

        /** @brief Parses a value at the given depth. */
        TParseResult<FParserValue> ParseValue ( const USize Depth );

        /** @brief Parses an object at the given location and depth. */
        TParseResult<FParserValue> ParseObject ( const FParserLocation InLocation, const USize Depth );

        /** @brief Parses an array at the given location and depth. */
        TParseResult<FParserValue> ParseArray ( const FParserLocation InLocation, const USize Depth );

        /** @brief Parses a number at the given location. */
        TParseResult<FParserValue> ParseNumber ( const FParserLocation InLocation );

        /** @brief Parses a string at the given location. */
        TParseResult<FParserValue> ParseString ( const FParserLocation InLocation );

        /** @brief Parses a true value at the given location. */
        TParseResult<FParserValue> ParseTrue ( const FParserLocation InLocation );

        /** @brief Parses a false value at the given location. */
        TParseResult<FParserValue> ParseFalse ( const FParserLocation InLocation );

        /** @brief Parses a null value at the given location. */
        TParseResult<FParserValue> ParseNull ( const FParserLocation InLocation );

        /** @brief Parses a given literal with its given value */
        TParseResult<FParserValue> ParseLiteral ( const FStringView InLiteral, FParserValue InValue );

    private:

        Internal::FParserScanner Scanner;
        FStringView Text;
    };

} // namespace Parser

} // namespace Lumen

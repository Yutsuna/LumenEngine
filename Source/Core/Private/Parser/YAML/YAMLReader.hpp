/**
 * @file YAMLReader.hpp
 * @brief YAML configuration-subset reader definition.
 */

#pragma once

#include <Parser/ParserError.hpp>
#include <Parser/ParserScanner.hpp>
#include <Parser/ParserValue.hpp>

#include <String/StringView.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace Parser
{

    namespace Internal
    {

        /**
         * @struct FYAMLLine
         * @brief One content line of the document, tagged with its indentation and 1-based number.
         */
        struct FYAMLLine
        {
            USize Indent;        /**< Count of leading spaces. */
            FStringView Content; /**< Trimmed content, comments stripped; never empty. */
            USize Number;        /**< 1-based line number in the source text. */
        };

    } // namespace Internal

    /**
     * @class FYAMLReader
     * @brief YAML configuration-subset reader.
     */
    class FYAMLReader
    {
    public:

        /** @brief Constructs a YAML reader with the given text to parse. */
        explicit FYAMLReader ( const Lumen::FStringView InText );

        /** @brief Parses the YAML text into a parser value. */
        Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Parse ();

        /** @brief YAML 1.2-core plain scalar typing. Shared by reader and writer (NeedsQuote). */
        [[nodiscard]] static FParserValue ClassifyPlain ( const FStringView InText, const USize InLine );

    private:

        /** @brief Parses a block at the given indent and depth. */
        TParseResult<FParserValue> ParseBlock ( const USize Indent, const USize Depth );

        /** @brief Parses a sequence block at the given indent and depth. */
        TParseResult<FParserValue> ParseSequence ( const USize BlockIndent, const USize Depth );

        /** @brief Parses a mapping block at the given indent and depth. */
        TParseResult<FParserValue> ParseMapping ( const USize BlockIndent, const USize Depth );

        /** @brief Parses a quoted or plain key at the given line. */
        TParseResult<FString> ParseKey ( const FStringView InKey, const USize InLine );

        /** @brief Parses an inline scalar or flow collection. */
        TParseResult<FParserValue> ParseInline ( const FStringView InContent, const USize InLine, const USize Depth );

        /** @brief Parses a flow collection ([...] or {...}). */
        TParseResult<FParserValue> ParseFlow ( Internal::FParserScanner &InScanner, const USize Depth );

        /** @brief Parses a flow mapping key. */
        TParseResult<FString> ParseFlowKey ( Internal::FParserScanner &InScanner );

        /** @brief Parses a flow value. */
        TParseResult<FParserValue> ParseFlowValue ( Internal::FParserScanner &InScanner, const USize Depth );

        /** @brief Parses a quoted scalar. */
        TParseResult<FParserValue> ParseQuotedScalar ( const FStringView InContent, const USize InLine, const AnsiChar InQuote );

    private:

        FStringView Text;
        TVector<Internal::FYAMLLine> Lines;
        USize Index = 0;
    };

} // namespace Parser

} // namespace Lumen

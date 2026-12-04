/**
 * @file TOMLReader.hpp
 * @brief TOML configuration-subset reader definition.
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

    /**
     * @class FTOMLReader
     * @brief TOML configuration-subset reader.
     */
    class FTOMLReader
    {
    public:

        /** @brief Constructs a TOML reader with the given text to parse. */
        explicit FTOMLReader ( const Lumen::FStringView InText );

        /** @brief Parses the TOML text into a parser value. */
        Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Parse ();

        /** @brief TOML bare-key character (A-Za-z0-9_-). Shared by reader and writer. */
        [[nodiscard]] static Bool IsBareKeyChar ( const Lumen::AnsiChar InCharacter );

    private:

        /** @brief Skips spaces, tabs, newlines and '#' comments. */
        void SkipBlanks ();

        /** @brief Skips a '#' comment up to the end of the line. */
        void SkipComment ();

        /** @brief Consumes trailing blanks and comment; true at end of line or input. */
        Bool EndOfLine ();

        /** @brief Parses a single-quoted literal string (no escapes). */
        TParseResult<FString> ParseLiteralString ();

        /** @brief Parses one key segment: bare, basic-quoted or literal-quoted. */
        TParseResult<FString> ParseKeySegment ();

        /** @brief Parses a dotted key path ("a.b.'c d'"). */
        TParseResult<TVector<FString>> ParseKeyPath ();

        /** @brief Walks Path creating missing tables; bInAll also descends into the last segment. */
        TParseResult<FParserValue *> Navigate ( FParserValue &Root, const TVector<FString> &Path, const Bool bInAll );

        /** @brief Inserts Value at Path under Table; fails on duplicate keys and non-table parents. */
        TParseResult<void> InsertKey ( FParserValue &Table, const TVector<FString> &Path, FParserValue Value );

        /** @brief Parses a value at the given depth. */
        TParseResult<FParserValue> ParseValue ( const USize Depth );

        /** @brief Parses a bare (unquoted) token: boolean, integer or float. */
        TParseResult<FParserValue> ParseBareToken ( const FParserLocation InLocation );

        /** @brief Classifies a bare token into a boolean, integer or float value. */
        TParseResult<FParserValue> ClassifyToken ( const FStringView Token, const FParserLocation InLocation );

        /** @brief Parses a based (hex/oct/bin) integer token. */
        TParseResult<FParserValue> ParseInteger ( const FStringView Token, const FParserLocation InLocation );

        /** @brief Parses a basic (double-quoted) string value. */
        TParseResult<FParserValue> ParseStringQuoted ( const FParserLocation InLocation );

        /** @brief Parses a literal (single-quoted) string value. */
        TParseResult<FParserValue> ParseStringLiteral ( const FParserLocation InLocation );

        /** @brief Parses an array at the given location and depth. */
        TParseResult<FParserValue> ParseArray ( const FParserLocation InLocation, const USize Depth );

        /** @brief Parses an inline table at the given location and depth. */
        TParseResult<FParserValue> ParseInlineTable ( const FParserLocation InLocation, const USize Depth );

    private:

        Internal::FParserScanner Scanner;
    };

} // namespace Parser

} // namespace Lumen

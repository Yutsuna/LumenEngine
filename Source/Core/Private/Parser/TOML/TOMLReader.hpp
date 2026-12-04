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

    private:

        void SkipComment ();
        void SkipBlanks ();
        Bool EndOfLine ();

    private:

        TParseResult<FParserValue *> Navigate ( FParserValue &Root, const TVector<FString> &Path, const Bool bAll );
        TParseResult<void> InsertKey ( FParserValue &Table, const TVector<FString> &Path, FParserValue Value );
        TParseResult<FParserValue> ClassifyToken ( const FStringView Token, const FParserLocation InLocation );

    private:

        TParseResult<FString> ParseLiteralString ();
        TParseResult<FString> ParseKeySegment ();
        TParseResult<TVector<FString>> ParseKeyPath ();

        TParseResult<FParserValue> ParseInteger ( const FStringView Token, const FParserLocation InLocation );
        TParseResult<FParserValue> ParseStringQuoted ( const FParserLocation InLocation );
        TParseResult<FParserValue> ParseStringLiteral ( const FParserLocation InLocation );
        TParseResult<FParserValue> ParseArray ( const FParserLocation InLocation, const USize Depth );
        TParseResult<FParserValue> ParseInlineTable ( const FParserLocation InLocation, const USize Depth );
        TParseResult<FParserValue> ParseValue ( const USize Depth );
        TParseResult<FParserValue> ParseBareToken ( const FParserLocation InLocation );

    private:

        Internal::FParserScanner Scanner;
    };

} // namespace Parser

} // namespace Lumen

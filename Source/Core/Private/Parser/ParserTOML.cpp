/**
 * @file ParserTOML.cpp
 * @brief TOML configuration-subset reader and writer.
 */

#include <Parser/ParserScanner.hpp>
#include <Parser/ParserTOML.hpp>

#include <Parser/TOML/TOMLReader.hpp>
#include <Parser/TOML/TOMLWriter.hpp>

/**
 * Public
 */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Lumen::Parser::ReadTOML ( const FStringView InText )
{
    FTOMLReader Reader( StripBOM( InText ) );
    return Reader.Parse();
}

Lumen::FString Lumen::Parser::WriteTOML ( const FParserValue &InValue )
{
    FString Out;
    FTOMLWriter::WriteValue( Out, InValue );
    return Out;
}

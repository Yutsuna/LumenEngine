/**
 * @file ParserYAML.cpp
 * @brief YAML configuration-subset reader and writer.
 */

#include <Parser/ParserScanner.hpp>
#include <Parser/ParserYAML.hpp>

#include <Parser/YAML/YAMLReader.hpp>
#include <Parser/YAML/YAMLWriter.hpp>

/**
 * Public
 */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Lumen::Parser::ReadYAML ( const FStringView InText )
{
    FYAMLReader Reader( StripBOM( InText ) );
    return Reader.Parse();
}

Lumen::FString Lumen::Parser::WriteYAML ( const FParserValue &InValue, const USize InIndentSize )
{
    FString Out;
    FYAMLWriter::WriteValue( Out, InValue, InIndentSize );
    return Out;
}

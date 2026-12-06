/**
 * @file ParserJSON.cpp
 * @brief Recursive-descent JSON reader and JSON writer.
 */

#include <Parser/ParserJSON.hpp>
#include <Parser/ParserScanner.hpp>

#include <Parser/JSON/JSONReader.hpp>
#include <Parser/JSON/JSONWriter.hpp>

/**
 * Public
 */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Lumen::Parser::ReadJSON ( const FStringView InText )
{
    FJSONReader Reader( StripBOM( InText ) );
    return Reader.Parse();
}

/* */

Lumen::FString Lumen::Parser::WriteJSON ( const FParserValue &InValue, const FJSONOptions &InOptions )
{
    FString Out;
    FJSONWriter::WriteValue( Out, InValue, InOptions, 0 );

    return Out;
}

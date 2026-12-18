/**
 * @file ConsoleFormat.cpp
 * @brief Console value printing.
 */

#include <Console/ConsoleFormat.hpp>

#include <Parser/ParserJSON.hpp>

/**
 * Public
 */

Lumen::FString Lumen::DevConsole::FormatConsoleValue ( const Script::FValue &InValue ) noexcept
{
    if ( InValue.Kind == Parser::EValueKind::String )
    {
        return InValue.Text;
    }

    const Bool bStructured = InValue.Kind == Parser::EValueKind::Array or InValue.Kind == Parser::EValueKind::Object;
    return Parser::WriteJSON( InValue, Parser::FJSONOptions{ .bPretty = bStructured, .IndentSize = 2ULL } );
}

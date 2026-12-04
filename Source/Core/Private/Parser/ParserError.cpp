/**
 * @file ParserError.cpp
 * @brief Implementation of parser error types.
 */

#include <Parser/ParserError.hpp>
#include <format>

/**
 * Public
 */

Lumen::FString Lumen::Parser::FParserError::ToString () const noexcept
{
    try
    {
        FString Out;

        if ( not Source.empty() )
        {
            Out.append( Source );
            Out.append( ": " );
        }

        Out.append( Meta::EnumName( Code ) );
        Out.append( ": " );
        Out.append( Message );

        if ( not Path.empty() )
        {
            std::format_to( std::back_inserter( Out ), " (at '{}')", Path );
        }

        if ( Location.Line != 0 )
        {
            std::format_to( std::back_inserter( Out ), " [line {}, column {}]", Location.Line, Location.Column );
        }

        return Out;
    }
    catch ( ... )
    {
        return {};
    }
}

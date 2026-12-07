/**
 * @file JSONWriter.cpp
 * @brief JSON writer implementation.
 */

#include <Parser/JSON/JSONWriter.hpp>

#include <String/StringUtils.hpp>

#include <cmath>
#include <format>

/**
 * Private
 */

namespace
{

void WriteArray /**< NOLINT(misc-no-recursion) */ ( Lumen::FString &Out,
                                                    const Lumen::Parser::FParserValue &InValue,
                                                    const Lumen::Parser::FJSONOptions &InOptions,
                                                    const Lumen::USize Depth )
{
    Out.push_back( '[' );
    for ( Lumen::USize Index = 0; Index < InValue.Items.size(); ++Index )
    {
        if ( Index != 0 )
        {
            Out.push_back( ',' );
        }
        Lumen::Parser::FJSONWriter::WriteBreak( Out, InOptions, Depth + 1 );
        Lumen::Parser::FJSONWriter::WriteValue( Out, InValue.Items.at( Index ), InOptions, Depth + 1 );
    }

    if ( not InValue.Items.empty() )
    {
        Lumen::Parser::FJSONWriter::WriteBreak( Out, InOptions, Depth );
    }

    Out.push_back( ']' );
}

/* */

void WriteObject /**< NOLINT(misc-no-recursion) */ ( Lumen::FString &Out,
                                                     const Lumen::Parser::FParserValue &InValue,
                                                     const Lumen::Parser::FJSONOptions &InOptions,
                                                     const Lumen::USize Depth )
{
    Out.push_back( '{' );

    for ( Lumen::USize Index = 0; Index < InValue.Keys.size(); ++Index )
    {
        if ( Index != 0 )
        {
            Out.push_back( ',' );
        }

        Lumen::Parser::FJSONWriter::WriteBreak( Out, InOptions, Depth + 1 );
        Lumen::AppendJsonQuotedString( Out, InValue.Keys.at( Index ) );
        Out.append( InOptions.bPretty ? ": " : ":" );
        Lumen::Parser::FJSONWriter::WriteValue( Out, InValue.Items.at( Index ), InOptions, Depth + 1 );
    }

    if ( not InValue.Keys.empty() )
    {
        Lumen::Parser::FJSONWriter::WriteBreak( Out, InOptions, Depth );
    }

    Out.push_back( '}' );
}

/* */

inline void WriteNull ( Lumen::FString &Out )
{
    Out.append( "null" );
}

/* */

inline void WriteFloat ( Lumen::FString &Out, const Lumen::Float64 InValue )
{
    if ( std::isfinite( InValue ) )
    {
        std::format_to( std::back_inserter( Out ), "{}", InValue );
    }
    else
    {
        Out.append( "null" );
    }
}

} // namespace

/**
 * Static
 */

void Lumen::Parser::FJSONWriter::WriteBreak ( FString &Out, const FJSONOptions &InOptions, const USize Depth )
{
    if ( not InOptions.bPretty )
    {
        return;
    }
    Out.push_back( '\n' );
    Out.append( Depth * InOptions.IndentSize, ' ' );
}

/* */

void Lumen::Parser::FJSONWriter::WriteScalar ( FString &Out, const FParserValue &InValue )
{
    switch ( InValue.Kind )
    {
    case EValueKind::Null:
        WriteNull( Out );
        break;
    case EValueKind::Bool:
        Lumen::AppendBool( Out, InValue.bBoolean );
        break;
    case EValueKind::Integer:
        Lumen::AppendSignedInteger( Out, InValue.Magnitude, InValue.bNegative );
        break;
    case EValueKind::Float:
        WriteFloat( Out, InValue.Real );
        break;
    default:
        Lumen::AppendJsonQuotedString( Out, InValue.Text );
        break;
    }
}

/* */

void Lumen::Parser::FJSONWriter::WriteValue /**< NOLINT(misc-no-recursion) */
    ( FString &Out, const FParserValue &InValue, const FJSONOptions &InOptions, const USize Depth )
{
    switch ( InValue.Kind )
    {
    case EValueKind::Array:
        WriteArray( Out, InValue, InOptions, Depth );
        break;
    case EValueKind::Object:
        WriteObject( Out, InValue, InOptions, Depth );
        break;
    default:
        WriteScalar( Out, InValue );
        break;
    }
}

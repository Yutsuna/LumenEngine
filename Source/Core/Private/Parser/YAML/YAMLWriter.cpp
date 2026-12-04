/**
 * @file YAMLWriter.cpp
 * @brief YAML writer implementation.
 */

#include <Parser/YAML/YAMLWriter.hpp>

#include <Parser/ParserScanner.hpp>
#include <Parser/YAML/YAMLReader.hpp>

/**
 * Private
 */

namespace
{

/** @brief True when InText cannot be written plain and must be quoted. */
Lumen::Bool NeedsQuote ( const Lumen::FStringView InText )
{
    /**
     * INFO: Empty text and text with leading/trailing blanks cannot round-trip plain
     */

    if ( InText.empty() or Lumen::TrimBlanks( InText ) != InText )
    {
        return true;
    }

    /**
     * INFO: Indicator characters are forbidden in first position
     */

    const Lumen::AnsiChar First = InText.front();
    if ( First == '-' or First == '?' or First == ':' or First == ',' or First == '[' or First == ']' or First == '{' or
         First == '}' or First == '#' or First == '&' or First == '*' or First == '!' or First == '|' or First == '>' or
         First == '\'' or First == '"' or First == '%' or First == '@' or First == '`' )
    {
        return true;
    }

    /**
     * INFO: ': ' and ' #' would be read back as a mapping or a comment; a trailing ':' as a key
     */

    if ( InText.contains( ": " ) or InText.contains( " #" ) or InText.back() == ':' )
    {
        return true;
    }

    /**
     * INFO: Raw control characters must be escaped
     */

    for ( const Lumen::AnsiChar Character : InText )
    {
        if ( static_cast<Lumen::UInt8>( Character ) < 0x20 )
        {
            return true;
        }
    }

    /**
     * INFO: Quote anything the reader would not read back as a plain string (type-preserving round-trip)
     */

    return Lumen::Parser::FYAMLReader::ClassifyPlain( InText, 0 ).Kind != Lumen::Parser::EValueKind::String;
}

/* */

/** @brief Writes a key or string scalar, quoted when needed. */
void WriteKeyOrString ( Lumen::FString &Out, const Lumen::FStringView InText )
{
    if ( NeedsQuote( InText ) )
    {
        Lumen::Parser::Internal::WriteQuotedString( Out, InText );
    }
    else
    {
        Out.append( InText );
    }
}

/* */

/** @brief Writes a scalar value: null, bool, integer, float or string. */
void WriteScalar ( Lumen::FString &Out, const Lumen::Parser::FParserValue &InValue )
{
    switch ( InValue.Kind )
    {
    case Lumen::Parser::EValueKind::Null:
        Out.append( "null" );
        break;
    case Lumen::Parser::EValueKind::Bool:
        Lumen::Parser::Internal::WriteBool( Out, InValue.bBoolean );
        break;
    case Lumen::Parser::EValueKind::Integer:
        Lumen::Parser::Internal::WriteInteger( Out, InValue.Magnitude, InValue.bNegative );
        break;
    case Lumen::Parser::EValueKind::Float:
        Lumen::Parser::Internal::WriteFloatKindPreserving( Out, InValue.Real, ".nan", ".inf" );
        break;
    default:
        WriteKeyOrString( Out, InValue.Text );
        break;
    }
}

/* */

void WriteBlock ( Lumen::FString &Out, const Lumen::Parser::FParserValue &InValue, Lumen::USize Depth, Lumen::USize IndentSize );

/* */

/** @brief Writes the value part after "Key:" or "-": inline scalar, " {}"/" []" placeholder, or a nested block. */
void WriteChild ( Lumen::FString &Out,
                  const Lumen::Parser::FParserValue &InChild,
                  const Lumen::USize Depth,
                  const Lumen::USize IndentSize )
{
    /**
     * INFO: Collections go on their own deeper-indented block; empty ones become flow placeholders
     */

    if ( InChild.Kind == Lumen::Parser::EValueKind::Object or InChild.Kind == Lumen::Parser::EValueKind::Array )
    {
        const Lumen::Bool bEmpty =
            InChild.Kind == Lumen::Parser::EValueKind::Object ? InChild.Keys.empty() : InChild.Items.empty();
        if ( bEmpty )
        {
            Out.append( InChild.Kind == Lumen::Parser::EValueKind::Object ? " {}\n" : " []\n" );
        }
        else
        {
            Out.push_back( '\n' );
            Out.append( ( Depth + 1 ) * IndentSize, ' ' );
            WriteBlock( Out, InChild, Depth + 1, IndentSize );
        }
        return;
    }

    /**
     * INFO: Scalars stay on the same line
     */

    Out.push_back( ' ' );
    WriteScalar( Out, InChild );
    Out.push_back( '\n' );
}

/* */

/** @brief Writes a mapping or sequence block at the given depth. */
void WriteBlock ( Lumen::FString &Out,
                  const Lumen::Parser::FParserValue &InValue,
                  const Lumen::USize Depth,
                  const Lumen::USize IndentSize )
{
    /**
     * INFO: Write a mapping: "Key:" then its value part
     */

    if ( InValue.Kind == Lumen::Parser::EValueKind::Object )
    {
        for ( Lumen::USize Index = 0; Index < InValue.Keys.size(); ++Index )
        {
            if ( Index != 0 )
            {
                Out.append( Depth * IndentSize, ' ' );
            }
            WriteKeyOrString( Out, InValue.Keys[Index] );
            Out.push_back( ':' );
            WriteChild( Out, InValue.Items[Index], Depth, IndentSize );
        }
    }

    /**
     * INFO: Write a sequence: "-" then its value part
     */

    else if ( InValue.Kind == Lumen::Parser::EValueKind::Array )
    {
        for ( Lumen::USize Index = 0; Index < InValue.Items.size(); ++Index )
        {
            if ( Index != 0 )
            {
                Out.append( Depth * IndentSize, ' ' );
            }
            Out.push_back( '-' );
            WriteChild( Out, InValue.Items[Index], Depth, IndentSize );
        }
    }
}

} // namespace

/**
 * Public
 */

void Lumen::Parser::FYAMLWriter::WriteValue ( FString &Out, const FParserValue &InValue, const USize InIndentSize )
{
    /**
     * INFO: A non-empty collection is written as a block; an empty one as a flow placeholder
     */

    if ( InValue.Kind == EValueKind::Object )
    {
        if ( InValue.Keys.empty() )
        {
            Out.append( "{}\n" );
            return;
        }
        WriteBlock( Out, InValue, 0, InIndentSize );
    }
    else if ( InValue.Kind == EValueKind::Array )
    {
        if ( InValue.Items.empty() )
        {
            Out.append( "[]\n" );
            return;
        }
        WriteBlock( Out, InValue, 0, InIndentSize );
    }

    /**
     * INFO: A scalar document is a single line
     */

    else
    {
        WriteScalar( Out, InValue );
        Out.push_back( '\n' );
    }
}

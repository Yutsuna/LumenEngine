/**
 * @file TOMLWriter.cpp
 * @brief TOML writer implementation.
 */

#include <Parser/TOML/TOMLWriter.hpp>

#include <Parser/ParserScanner.hpp>
#include <Parser/TOML/TOMLReader.hpp>

#include <Algo/AnyOf.hpp>

/**
 * Private
 */

namespace
{

/** @brief True when InKey cannot be written bare and must be quoted. */
Lumen::Bool NeedsQuote ( const Lumen::FStringView InKey )
{
    if ( InKey.empty() )
    {
        return true;
    }
    return Lumen::Algo::AnyOf( InKey, [] ( const Lumen::AnsiChar Character )
    {
        return not Lumen::Parser::FTOMLReader::IsBareKeyChar( Character );
    } );
}

/* */

/** @brief Writes a key, bare when possible, basic-quoted otherwise. */
void WriteKey ( Lumen::FString &Out, const Lumen::FStringView InKey )
{
    if ( NeedsQuote( InKey ) )
    {
        Lumen::Parser::Internal::WriteQuotedString( Out, InKey );
    }
    else
    {
        Out.append( InKey );
    }
}

/* */

void WriteInline ( Lumen::FString &Out, const Lumen::Parser::FParserValue &InValue );
void WriteTable ( Lumen::FString &Out, const Lumen::Parser::FParserValue &InValue, const Lumen::TVector<Lumen::FString> &InPath );

/* */

/** @brief Writes an array on a single line; objects inside become inline tables. */
void WriteArray /**< NOLINT(misc-no-recursion) */ ( Lumen::FString &Out, const Lumen::Parser::FParserValue &InValue )
{
    Out.push_back( '[' );
    for ( Lumen::USize Index = 0; Index < InValue.Items.size(); ++Index )
    {
        if ( Index != 0 )
        {
            Out.append( ", " );
        }
        WriteInline( Out, InValue.Items[Index] );
    }
    Out.push_back( ']' );
}

/* */

/** @brief Writes an object as a single-line inline table; null members are omitted. */
void WriteInlineTable /**< NOLINT(misc-no-recursion) */ ( Lumen::FString &Out, const Lumen::Parser::FParserValue &InValue )
{
    Out.push_back( '{' );
    Lumen::Bool bFirst = true;

    for ( Lumen::USize Index = 0; Index < InValue.Keys.size(); ++Index )
    {
        if ( InValue.Items[Index].Kind == Lumen::Parser::EValueKind::Null )
        {
            continue;
        }
        if ( not bFirst )
        {
            Out.append( ", " );
        }
        bFirst = false;
        WriteKey( Out, InValue.Keys[Index] );
        Out.append( " = " );
        WriteInline( Out, InValue.Items[Index] );
    }
    Out.push_back( '}' );
}

/* */

/** @brief Writes a value on a single line: bool, integer, float, string, array or inline table. */
void WriteInline /**< NOLINT(misc-no-recursion) */ ( Lumen::FString &Out, const Lumen::Parser::FParserValue &InValue )
{
    switch ( InValue.Kind )
    {
    case Lumen::Parser::EValueKind::Null:
        /** NOTE: TOML has no null; inside arrays and inline tables emit an empty string */
        Lumen::Parser::Internal::WriteQuotedString( Out, "" );
        break;
    case Lumen::Parser::EValueKind::Bool:
        Lumen::Parser::Internal::WriteBool( Out, InValue.bBoolean );
        break;
    case Lumen::Parser::EValueKind::Integer:
        Lumen::Parser::Internal::WriteInteger( Out, InValue.Magnitude, InValue.bNegative );
        break;
    case Lumen::Parser::EValueKind::Float:
        Lumen::Parser::Internal::WriteFloatKindPreserving( Out, InValue.Real, "nan", "inf" );
        break;
    case Lumen::Parser::EValueKind::Array:
        WriteArray( Out, InValue );
        break;
    case Lumen::Parser::EValueKind::Object:
        WriteInlineTable( Out, InValue );
        break;
    default:
        Lumen::Parser::Internal::WriteQuotedString( Out, InValue.Text );
        break;
    }
}

/* */

/** @brief Writes a "Key = Value" assignment, without the trailing newline. */
void WriteKeyValue ( Lumen::FString &Out, const Lumen::FStringView InKey, const Lumen::Parser::FParserValue &InValue )
{
    WriteKey( Out, InKey );
    Out.append( " = " );
    WriteInline( Out, InValue );
}

/* */

/** @brief Writes the "[Path.Key]" header of a sub-table, then its body. */
void WriteSubTable /**< NOLINT(misc-no-recursion) */ ( Lumen::FString &Out,
                                                       const Lumen::FStringView InKey,
                                                       const Lumen::Parser::FParserValue &InValue,
                                                       const Lumen::TVector<Lumen::FString> &InPath )
{
    Lumen::TVector<Lumen::FString> SubPath = InPath;
    SubPath.push_back( Lumen::FString( InKey ) );

    Out.append( "\n[" );
    for ( Lumen::USize Segment = 0; Segment < SubPath.size(); ++Segment )
    {
        if ( Segment != 0 )
        {
            Out.push_back( '.' );
        }
        WriteKey( Out, SubPath[Segment] );
    }
    Out.append( "]\n" );

    WriteTable( Out, InValue, SubPath );
}

/* */

/**
 * @brief Writes a table body: scalars and arrays first, then sub-tables under their own header.
 *        Null members are omitted (TOML has no null; absent = default kept).
 */
void WriteTable /**< NOLINT(misc-no-recursion) */ ( Lumen::FString &Out,
                                                    const Lumen::Parser::FParserValue &InValue,
                                                    const Lumen::TVector<Lumen::FString> &InPath )
{
    /**
     * INFO: Scalars and arrays come first
     */

    for ( Lumen::USize Index = 0; Index < InValue.Keys.size(); ++Index )
    {
        const Lumen::Parser::FParserValue &Child = InValue.Items[Index];
        if ( Child.Kind == Lumen::Parser::EValueKind::Object or Child.Kind == Lumen::Parser::EValueKind::Null )
        {
            continue;
        }
        WriteKeyValue( Out, InValue.Keys[Index], Child );
        Out.push_back( '\n' );
    }

    /**
     * INFO: Sub-tables come after, each under its own [Header]
     */

    for ( Lumen::USize Index = 0; Index < InValue.Keys.size(); ++Index )
    {
        const Lumen::Parser::FParserValue &Child = InValue.Items[Index];
        if ( Child.Kind != Lumen::Parser::EValueKind::Object )
        {
            continue;
        }
        WriteSubTable( Out, InValue.Keys[Index], Child, InPath );
    }
}

} // namespace

/**
 * Static
 */

void Lumen::Parser::FTOMLWriter::WriteValue ( FString &Out, const FParserValue &InValue )
{
    if ( InValue.Kind == EValueKind::Object )
    {
        WriteTable( Out, InValue, {} );
    }
    else
    {
        WriteInline( Out, InValue );
    }
}

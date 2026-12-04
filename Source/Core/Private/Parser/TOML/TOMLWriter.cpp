/**
 * @file TOMLWriter.cpp
 * @brief TOML writer implementation.
 */

#include <Parser/ParserScanner.hpp>
#include <Parser/TOML/TOMLReader.hpp>
#include <Parser/TOML/TOMLWriter.hpp>

#include <Algo/AnyOf.hpp>

/**
 * Private
 */

namespace
{

Lumen::Bool IsBareKey ( const Lumen::FStringView InKey )
{
    if ( InKey.empty() )
    {
        return false;
    }
    return Lumen::Algo::AnyOf( InKey, [] ( Lumen::AnsiChar Character )
    {
        return not Lumen::Parser::FTOMLReader::IsBareKeyChar( Character );
    } );
}

/* */

void WriteInline ( Lumen::FString &Out, const Lumen::Parser::FParserValue &InValue );
void WriteTable ( Lumen::FString &Out, const Lumen::Parser::FParserValue &InValue, const Lumen::TVector<Lumen::FString> &InPath );
void WriteSubTable ( Lumen::FString &Out,
                     const Lumen::Parser::FParserValue &InValue,
                     const Lumen::TVector<Lumen::FString> &InPath );

/* */

void WriteKey ( Lumen::FString &Out, const Lumen::FStringView InKey )
{
    if ( IsBareKey( InKey ) )
    {
        Out.append( InKey );
    }
    else
    {
        Lumen::Parser::Internal::WriteQuotedString( Out, InKey );
    }
}

/* */

void WriteArray /**< NOLINT(misc-no-recursion) */
    ( Lumen::FString &Out, const Lumen::TVector<Lumen::Parser::FParserValue> &InValues )
{
    Out.push_back( '[' );
    for ( Lumen::USize Index = 0; Index < InValues.size(); ++Index )
    {
        if ( Index != 0 )
        {
            Out.append( ", " );
        }
        WriteInline( Out, InValues[Index] );
    }
    Out.push_back( ']' );
}

/* */

void WriteObject /**< NOLINT(misc-no-recursion) */
    ( Lumen::FString &Out, const Lumen::Parser::FParserValue &InValue )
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

void WriteScalar ( Lumen::FString &Out, const Lumen::FString &InKey, const Lumen::Parser::FParserValue &InValue )
{
    WriteKey( Out, InKey );
    Out.append( " = " );
    WriteInline( Out, InValue );
}

/* */

void WriteSubTable /** NOLINT(misc-no-recursion) */
    ( Lumen::FString &Out, const Lumen::Parser::FParserValue &InValue, const Lumen::TVector<Lumen::FString> &InPath )
{
    Lumen::TVector<Lumen::FString> SubPath = InPath;

    SubPath.push_back( InValue.Keys[Index] );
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

void WriteInline /**< NOLINT(misc-no-recursion) */
    ( Lumen::FString &Out, const Lumen::Parser::FParserValue &InValue )
{
    switch ( InValue.Kind )
    {
    case Lumen::Parser::EValueKind::Null:
        /** NOTE: TOML has no null; inside arrays/inline tables emit empty string */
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
    {
        WriteArray( Out, InValue.Items );
        break;
    }
    case Lumen::Parser::EValueKind::Object:
    {
        WriteObject( Out, InValue );
        break;
    }
    default:
        Lumen::Parser::Internal::WriteQuotedString( Out, InValue.Text );
        break;
    }
}

/* */

void WriteTable /**< NOLINT(misc-no-recursion) */
    ( Lumen::FString &Out, const Lumen::Parser::FParserValue &InValue, const Lumen::TVector<Lumen::FString> &InPath )
{
    /**
     * INFO: Scalars / arrays first, then sub-tables.
     *       Null members are omitted (absent = default kept).
     */

    for ( Lumen::USize Index = 0; Index < InValue.Keys.size(); ++Index )
    {
        const Lumen::Parser::FParserValue &Child = InValue.Items[Index];
        if ( Child.Kind == Lumen::Parser::EValueKind::Object or Child.Kind == Lumen::Parser::EValueKind::Null )
        {
            continue;
        }

        WriteScalar( Out, InValue.Keys[Index], Child );
        Out.push_back( '\n' );
    }

    /**
     * INFO: Sub-tables are written after scalars / arrays.
     */

    for ( Lumen::USize Index = 0; Index < InValue.Keys.size(); ++Index )
    {
        const Lumen::Parser::FParserValue &Child = InValue.Items[Index];
        if ( Child.Kind != Lumen::Parser::EValueKind::Object )
        {
            continue;
        }

        WriteTable( Out, Child, InPath );
        WriteSubTable( Out, Child, InPath );
    }
}

} // namespace

/**
 * Public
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

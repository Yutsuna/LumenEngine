/**
 * @file ParserScanner.cpp
 * @brief Parser-specific scanner helpers.
 */

#include <Parser/ParserScanner.hpp>

#include <String/StringUtils.hpp>

/**
 * Helpers
 */

Lumen::Bool Lumen::Parser::Internal::StripSign ( FStringView &InOutToken )
{
    if ( InOutToken.starts_with( '+' ) )
    {
        InOutToken.remove_prefix( 1 );
        return false;
    }
    if ( InOutToken.starts_with( '-' ) )
    {
        InOutToken.remove_prefix( 1 );
        return true;
    }
    return false;
}

/* */

Lumen::Parser::FParserValue
Lumen::Parser::Internal::MakeSignedInteger ( const UInt64 InMagnitude, const Bool bInNegative, const FParserLocation InLocation )
{
    return FParserValue::MakeInteger( InMagnitude, bInNegative and InMagnitude != 0, InLocation );
}

/* */

Lumen::Parser::FParserValue *Lumen::Parser::Internal::FindOrCreateObjectMember ( FParserValue &InNode,
                                                                                 const FStringView InKey,
                                                                                 const FParserLocation InLocation )
{
    if ( InNode.Kind != EValueKind::Object )
    {
        return nullptr;
    }
    if ( FParserValue *Existing = InNode.Find( InKey ) )
    {
        return Existing;
    }
    InNode.Append( FString( InKey ), FParserValue::MakeObject( InLocation ) );
    return &InNode.Items.back();
}

/* */

Lumen::Parser::TParseResult<Lumen::UInt32> Lumen::Parser::Internal::ReadHex4 ( FParserScanner &InScanner )
{
    UInt32 Value = 0;
    for ( Int32 Index = 0; Index < 4; ++Index )
    {

        const AnsiChar Character = InScanner.Take();
        UInt32 Digit; /**< NOLINT(cppcoreguidelines-init-variables) */

        if ( Character >= '0' and Character <= '9' )
        {
            Digit = static_cast<UInt32>( Character - '0' );
        }
        else if ( Character >= 'a' and Character <= 'f' )
        {
            Digit = static_cast<UInt32>( Character - 'a' + 10 );
        }
        else if ( Character >= 'A' and Character <= 'F' )
        {
            Digit = static_cast<UInt32>( Character - 'A' + 10 );
        }

        else
        {
            return InScanner.Fail( EParseErrorCode::SyntaxError, "invalid \\u escape: expected 4 hexadecimal digits" );
        }
        Value = ( Value << 4U ) | Digit;
    }
    return Value;
}

/* */

Lumen::Parser::TParseResult<Lumen::FString> Lumen::Parser::Internal::ReadQuotedString ( FParserScanner &InScanner,
                                                                                        const AnsiChar InQuote )
{
    InScanner.Take();
    FString Out;

    while ( true )
    {
        if ( InScanner.AtEnd() )
        {
            return InScanner.Fail( EParseErrorCode::SyntaxError, "unterminated string" );
        }
        const AnsiChar Character = InScanner.Peek();
        if ( Character == InQuote )
        {
            InScanner.Take();
            return Out;
        }
        if ( static_cast<UInt8>( Character ) < 0x20 )
        {
            return InScanner.Fail( EParseErrorCode::SyntaxError, "raw control character in string: escape it" );
        }
        if ( Character != '\\' )
        {
            Out.push_back( InScanner.Take() );
            continue;
        }
        InScanner.Take();
        switch ( InScanner.Take() )
        {
        case '"':
            Out.push_back( '"' );
            break;
        case '\\':
            Out.push_back( '\\' );
            break;
        case '/':
            Out.push_back( '/' );
            break;
        case 'b':
            Out.push_back( '\b' );
            break;
        case 'f':
            Out.push_back( '\f' );
            break;
        case 'n':
            Out.push_back( '\n' );
            break;
        case 'r':
            Out.push_back( '\r' );
            break;
        case 't':
            Out.push_back( '\t' );
            break;
        case 'u':
        {
            LUMEN_EXPECT( High, ReadHex4( InScanner ) );
            UInt32 CodePoint = High;
            if ( CodePoint >= 0xD800 and CodePoint <= 0xDBFF )
            {
                if ( not InScanner.Eat( '\\' ) or not InScanner.Eat( 'u' ) )
                {
                    return InScanner.Fail( EParseErrorCode::SyntaxError, "high surrogate not followed by \\u low surrogate" );
                }
                LUMEN_EXPECT( Low, ReadHex4( InScanner ) );
                if ( Low < 0xDC00 or Low > 0xDFFF )
                {
                    return InScanner.Fail( EParseErrorCode::SyntaxError, "invalid low surrogate" );
                }
                CodePoint = 0x10000 + ( ( CodePoint - 0xD800 ) << 10U ) + ( Low - 0xDC00 );
            }
            else if ( CodePoint >= 0xDC00 and CodePoint <= 0xDFFF )
            {
                return InScanner.Fail( EParseErrorCode::SyntaxError, "lone low surrogate" );
            }
            Lumen::AppendUTF8( Out, CodePoint );
            break;
        }
        default:
            return InScanner.Fail( EParseErrorCode::SyntaxError, "unknown escape sequence" );
        }
    }
}

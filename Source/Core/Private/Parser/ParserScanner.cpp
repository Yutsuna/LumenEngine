/**
 * @file ParserScanner.cpp
 * @brief Implementation of FParserScanner.
 */

#include <Parser/ParserScanner.hpp>

#include <cmath>
#include <format>

/**
 * Public
 */

Lumen::Parser::Internal::FParserScanner::FParserScanner ( const FStringView InText, const USize InStartLine ) noexcept
    : Text( InText ), CurLine( InStartLine )
{
    /* */
}

/* */

Lumen::Bool Lumen::Parser::Internal::FParserScanner::AtEnd () const noexcept
{
    return Pos >= Text.size();
}

/* */

Lumen::AnsiChar Lumen::Parser::Internal::FParserScanner::Peek ( const USize Ahead ) const noexcept
{
    return Pos + Ahead < Text.size() ? Text[Pos + Ahead] : '\0';
}

/* */

Lumen::AnsiChar Lumen::Parser::Internal::FParserScanner::Take () noexcept
{
    if ( AtEnd() )
    {
        return '\0';
    }
    const AnsiChar Character = Text[Pos++];
    if ( Character == '\n' )
    {
        ++CurLine;
        CurColumn = 1;
    }
    else
    {
        ++CurColumn;
    }
    return Character;
}

/* */

Lumen::Bool Lumen::Parser::Internal::FParserScanner::Eat ( const AnsiChar InCharacter ) noexcept
{
    if ( not AtEnd() and Peek() == InCharacter )
    {
        Take();
        return true;
    }
    return false;
}

/* */

Lumen::Bool Lumen::Parser::Internal::FParserScanner::Eat ( const FStringView InWord ) noexcept
{
    if ( Text.compare( Pos, InWord.size(), InWord ) == 0 )
    {
        for ( USize Index = 0; Index < InWord.size(); ++Index )
        {
            Take();
        }
        return true;
    }
    return false;
}

/* */

void Lumen::Parser::Internal::FParserScanner::SkipSpaces () noexcept
{
    while ( not AtEnd() and IsSpace( Peek() ) )
    {
        Take();
    }
}

/* */

void Lumen::Parser::Internal::FParserScanner::SkipInlineSpaces () noexcept
{
    while ( not AtEnd() and IsBlank( Peek() ) )
    {
        Take();
    }
}

/* */

Lumen::FStringView Lumen::Parser::Internal::FParserScanner::Rest () const noexcept
{
    return Text.substr( Pos );
}

/* */

Lumen::FStringView Lumen::Parser::Internal::FParserScanner::Since ( const USize InStart ) const noexcept
{
    return Text.substr( InStart, Pos - InStart );
}

/* */

Lumen::USize Lumen::Parser::Internal::FParserScanner::GetPos () const noexcept
{
    return Pos;
}

/* */

Lumen::Parser::FParserLocation Lumen::Parser::Internal::FParserScanner::Loc () const noexcept
{
    return FParserLocation{ .Line = static_cast<UInt32>( CurLine ), .Column = static_cast<UInt32>( CurColumn ) };
}

/* */

Lumen::TUnexpected<Lumen::Parser::FParserError>
Lumen::Parser::Internal::FParserScanner::Fail ( const EParseErrorCode InCode, const FStringView InMessage ) const
{
    return ParseFailure( InCode, FString( InMessage ), Loc() );
}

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

void Lumen::Parser::Internal::AppendUTF8 ( FString &Out, const UInt32 InCodePoint )
{
    if ( InCodePoint <= 0x7F )
    {
        Out.push_back( static_cast<AnsiChar>( InCodePoint ) );
    }
    else if ( InCodePoint <= 0x7FF )
    {
        Out.push_back( static_cast<AnsiChar>( 0xC0 | ( InCodePoint >> 6 ) ) );
        Out.push_back( static_cast<AnsiChar>( 0x80 | ( InCodePoint & 0x3F ) ) );
    }
    else if ( InCodePoint <= 0xFFFF )
    {
        Out.push_back( static_cast<AnsiChar>( 0xE0 | ( InCodePoint >> 12 ) ) );
        Out.push_back( static_cast<AnsiChar>( 0x80 | ( ( InCodePoint >> 6 ) & 0x3F ) ) );
        Out.push_back( static_cast<AnsiChar>( 0x80 | ( InCodePoint & 0x3F ) ) );
    }
    else
    {
        Out.push_back( static_cast<AnsiChar>( 0xF0 | ( InCodePoint >> 18 ) ) );
        Out.push_back( static_cast<AnsiChar>( 0x80 | ( ( InCodePoint >> 12 ) & 0x3F ) ) );
        Out.push_back( static_cast<AnsiChar>( 0x80 | ( ( InCodePoint >> 6 ) & 0x3F ) ) );
        Out.push_back( static_cast<AnsiChar>( 0x80 | ( InCodePoint & 0x3F ) ) );
    }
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
        Value = ( Value << 4 ) | Digit;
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
                CodePoint = 0x10000 + ( ( CodePoint - 0xD800 ) << 10 ) + ( Low - 0xDC00 );
            }
            else if ( CodePoint >= 0xDC00 and CodePoint <= 0xDFFF )
            {
                return InScanner.Fail( EParseErrorCode::SyntaxError, "lone low surrogate" );
            }
            AppendUTF8( Out, CodePoint );
            break;
        }
        default:
            return InScanner.Fail( EParseErrorCode::SyntaxError, "unknown escape sequence" );
        }
    }
}

/* */

void Lumen::Parser::Internal::WriteQuotedString ( FString &Out, const FStringView InText )
{
    Out.push_back( '"' );
    for ( const AnsiChar Character : InText )
    {
        switch ( Character )
        {
        case '"':
            Out.append( "\\\"" );
            break;
        case '\\':
            Out.append( "\\\\" );
            break;
        case '\b':
            Out.append( "\\b" );
            break;
        case '\f':
            Out.append( "\\f" );
            break;
        case '\n':
            Out.append( "\\n" );
            break;
        case '\r':
            Out.append( "\\r" );
            break;
        case '\t':
            Out.append( "\\t" );
            break;
        default:
            if ( static_cast<UInt8>( Character ) < 0x20 )
            {
                std::format_to( std::back_inserter( Out ), "\\u{:04x}", static_cast<UInt8>( Character ) );
            }
            else
            {
                Out.push_back( Character );
            }
            break;
        }
    }
    Out.push_back( '"' );
}

/* */

void Lumen::Parser::Internal::WriteBool ( FString &Out, const Bool bInValue )
{
    Out.append( bInValue ? "true" : "false" );
}

/* */

void Lumen::Parser::Internal::WriteInteger ( FString &Out, const UInt64 InMagnitude, const Bool bInNegative )
{
    if ( bInNegative )
    {
        Out.push_back( '-' );
    }
    Out += ToString( InMagnitude );
}

/* */

void Lumen::Parser::Internal::WriteFloatKindPreserving ( FString &Out,
                                                         const Float64 InValue,
                                                         const FStringView InNanText,
                                                         const FStringView InInfText )
{
    if ( std::isnan( InValue ) )
    {
        Out.append( InNanText );
        return;
    }
    if ( std::isinf( InValue ) )
    {
        if ( InValue < 0 )
        {
            Out.push_back( '-' );
        }
        Out.append( InInfText );
        return;
    }
    const FString Formatted = std::format( "{}", InValue );
    Out += Formatted;
    if ( Formatted.find_first_of( ".eE" ) == FString::npos )
    {
        Out.append( ".0" );
    }
}

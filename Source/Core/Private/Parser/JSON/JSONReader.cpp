/**
 * @file JSONReader.cpp
 * @brief JSON reader implementation.
 */

#include <Parser/JSON/JSONReader.hpp>

#include <format>

/**
 * Private
 */

namespace
{

inline Lumen::Bool ScanRequiredDigits ( Lumen::Parser::Internal::FParserScanner &InScanner ) noexcept
{
    if ( not Lumen::IsDecimalDigit( InScanner.Peek() ) )
    {
        return false;
    }
    do
    {
        InScanner.Take();
    } while ( Lumen::IsDecimalDigit( InScanner.Peek() ) );
    return true;
}

} // namespace

/**
 * Public
 */

Lumen::Parser::FJSONReader::FJSONReader ( const Lumen::FStringView InText ) : Scanner( InText ), Text( InText )
{
    /* */
}

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Lumen::Parser::FJSONReader::Parse ()
{
    LUMEN_EXPECT( Root, ParseValue( 0 ) );
    Scanner.SkipSpaces();

    if ( not Scanner.AtEnd() )
    {
        return Scanner.Fail( Lumen::Parser::EParseErrorCode::SyntaxError, "trailing characters after JSON value" );
    }
    return Root;
}

/**
 * Private
 */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Lumen::Parser::FJSONReader::ParseValue /**< NOLINT(misc-no-recursion) */
    ( const USize Depth )
{
    Scanner.SkipSpaces();

    /**
     * INFO: Check if the scanner has reached the end of the input.
     */

    if ( Scanner.AtEnd() )
    {
        return Scanner.Fail( EParseErrorCode::SyntaxError, "unexpected end of JSON input" );
    }

    /**
     * INFO: Check if the nesting depth exceeds the maximum allowed depth.
     */

    if ( Depth > Internal::MaxDepth )
    {
        return Scanner.Fail( EParseErrorCode::SyntaxError, "maximum nesting depth exceeded" );
    }

    /**
     * INFO: Parse the value at the current position.
     */

    const FParserLocation Location = Scanner.Loc();
    switch ( Scanner.Peek() )
    {
    case '{':
        return ParseObject( Location, Depth );
    case '[':
        return ParseArray( Location, Depth );
    case '"':
        return ParseString( Location );
    case 't':
        return ParseTrue( Location );
    case 'f':
        return ParseFalse( Location );
    case 'n':
        return ParseNull( Location );
    default:
        if ( Scanner.Peek() == '-' or IsDecimalDigit( Scanner.Peek() ) )
        {
            return ParseNumber( Location );
        }
        return Scanner.Fail( EParseErrorCode::SyntaxError, "unexpected character: expected a JSON value" );
    }
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Lumen::Parser::FJSONReader::ParseObject /**< NOLINT(misc-no-recursion) */
    ( const FParserLocation InLocation, const USize Depth )
{

    /**
     * INFO: Consume the opening '{' and parse the object.
     */

    Scanner.Take();
    FParserValue Node = FParserValue::MakeObject( InLocation );
    Scanner.SkipSpaces();

    if ( Scanner.Eat( '}' ) )
    {
        return Node;
    }

    /**
     *  INFO: For each key-value pair, parse the key and value and append to the object.
     */

    while ( true )
    {

        /**
         * INFO: Skip spaces and check for the key.
         */

        Scanner.SkipSpaces();
        if ( Scanner.Peek() != '"' )
        {
            return Scanner.Fail( EParseErrorCode::SyntaxError, "expected a quoted object key" );
        }

        /**
         * INFO: Parse the key
         */

        LUMEN_EXPECT( Key, ReadQuotedString( Scanner, '"' ) );
        Scanner.SkipSpaces();
        if ( not Scanner.Eat( ':' ) )
        {
            return Scanner.Fail( EParseErrorCode::SyntaxError, "expected ':' after object key" );
        }

        /**
         * INFO: Parse the value
         */

        LUMEN_EXPECT( Child, ParseValue( Depth + 1 ) );
        if ( Node.HasKey( Key ) )
        {
            return MakeDuplicateKeyFailure( std::format( "duplicate key '{}'", Key ), Child.Location );
        }

        /**
         * INFO: And append it to the object.
         */
        Node.Append( std::move( Key ), std::move( Child ) );
        Scanner.SkipSpaces();

        /**
         * INFO: Skip spaces and check for the next key or closing brace.
         */

        if ( Scanner.Eat( ',' ) )
        {
            Scanner.SkipSpaces();
            if ( Scanner.Peek() == '}' )
            {
                return Scanner.Fail( EParseErrorCode::SyntaxError, "trailing comma in object" );
            }
            continue;
        }

        /**
         * INFO: Close the object with '}'
         */

        if ( Scanner.Eat( '}' ) )
        {
            return Node;
        }
        return Scanner.Fail( EParseErrorCode::SyntaxError, "expected ',' or '}' in object" );
    }
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Lumen::Parser::FJSONReader::ParseArray /**< NOLINT(misc-no-recursion) */
    ( const FParserLocation InLocation, const USize Depth )
{
    Scanner.Take();
    FParserValue Node = FParserValue::MakeArray( InLocation );
    Scanner.SkipSpaces();

    /**
     * INFO: Check for empty array
     */

    if ( Scanner.Eat( ']' ) )
    {
        return Node;
    }

    /**
     * INFO: Parse each value in the array
     */

    while ( true )
    {
        /**
         * INFO: +1 but depth is already incremented
         */

        LUMEN_EXPECT( Child, ParseValue( Depth + 1 ) );
        Node.Items.push_back( std::move( Child ) );
        Scanner.SkipSpaces();

        /**
         * INFO: Parse the next value in the array
         */
        if ( Scanner.Eat( ',' ) )
        {
            Scanner.SkipSpaces();
            if ( Scanner.Peek() == ']' )
            {
                return Scanner.Fail( EParseErrorCode::SyntaxError, "trailing comma in array" );
            }
            continue;
        }

        if ( Scanner.Eat( ']' ) )
        {
            return Node;
        }

        return Scanner.Fail( EParseErrorCode::SyntaxError, "expected ',' or ']' in array" );
    }
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
Lumen::Parser::FJSONReader::ParseNumber ( const FParserLocation InLocation )
{
    const USize Start    = Scanner.GetPos();
    const Bool bNegative = Scanner.Eat( '-' );

    /**
     * INFO: Parse the integer part of the number
     */

    if ( Scanner.Peek() == '0' )
    {
        Scanner.Take();
    }
    else if ( not ScanRequiredDigits( Scanner ) )
    {
        return Scanner.Fail( EParseErrorCode::SyntaxError, "invalid number: expected a digit" );
    }

    /**
     * INFO: Parse the fractional part of the number
     */

    Bool bReal = false;
    if ( Scanner.Eat( '.' ) )
    {
        bReal = true;
        if ( not ScanRequiredDigits( Scanner ) )
        {
            return Scanner.Fail( EParseErrorCode::SyntaxError, "invalid number: expected a digit after '.'" );
        }
    }

    /**
     * INFO: Parse the exponent part of the number
     */

    if ( Scanner.Peek() == 'e' or Scanner.Peek() == 'E' )
    {
        bReal = true;
        Scanner.Take();

        /**
         * INFO: Parse the sign of the exponent
         */

        if ( Scanner.Peek() == '+' or Scanner.Peek() == '-' )
        {
            Scanner.Take();
        }
        if ( not ScanRequiredDigits( Scanner ) )
        {
            return Scanner.Fail( EParseErrorCode::SyntaxError, "invalid number: expected exponent digits" );
        }
    }

    /**
     * INFO: Parse the token and convert it to a number
     */

    const FStringView Token = Text.substr( Start, Scanner.GetPos() - Start );

    if ( not bReal )
    {
        /**
         * INFO: If the number is not a real, parse it as an integer
         */

        const FStringView Digits = bNegative ? Token.substr( 1 ) : Token;
        UInt64 Magnitude; /**< NOLINT(cppcoreguidelines-init-variables) */
        if ( TryParseNumber( Digits, Magnitude ) )
        {
            return FParserValue::MakeInteger( Magnitude, bNegative and Magnitude != 0, InLocation );
        }
    }

    /**
     * INFO: Otherwise, parse it as a real
     */

    Float64 Real; /**< NOLINT(cppcoreguidelines-init-variables) */
    if ( TryParseNumber( Token, Real ) )
    {
        return FParserValue::MakeFloat( Real, InLocation );
    }

    return Scanner.Fail( EParseErrorCode::SyntaxError, "invalid or out-of-range number '" + FString( Token ) + "'" );
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
Lumen::Parser::FJSONReader::ParseString ( const FParserLocation InLocation )
{
    LUMEN_EXPECT( String, ReadQuotedString( Scanner, '"' ) );
    return FParserValue::MakeString( std::move( String ), InLocation );
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
Lumen::Parser::FJSONReader::ParseTrue ( const FParserLocation InLocation )
{
    return ParseLiteral( "true", FParserValue::MakeBool( true, InLocation ) );
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
Lumen::Parser::FJSONReader::ParseFalse ( const FParserLocation InLocation )
{
    return ParseLiteral( "false", FParserValue::MakeBool( false, InLocation ) );
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
Lumen::Parser::FJSONReader::ParseNull ( const FParserLocation InLocation )
{
    return ParseLiteral( "null", FParserValue::MakeNull( InLocation ) );
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Lumen::Parser::FJSONReader::ParseLiteral ( const FStringView InLiteral,
                                                                                                    FParserValue InValue )
{
    if ( Scanner.Eat( InLiteral ) )
    {
        return InValue;
    }
    return Scanner.Fail( Lumen::Parser::EParseErrorCode::SyntaxError, "invalid literal" );
}

/**
 * @file TOMLReader.cpp
 * @brief TOML configuration-subset reader implementation.
 */

#include <Parser/TOML/TOMLReader.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief True when a cleaned numeric token denotes a float (dot, exponent, inf, nan). */
inline Lumen::Bool IsRealNumber ( const Lumen::FStringView InToken ) noexcept
{
    return InToken.contains( '.' ) or InToken.contains( 'e' ) or InToken.contains( 'E' ) or InToken == "inf" or InToken == "nan";
}

} // namespace

/**
 * Public
 */

Lumen::Parser::FTOMLReader::FTOMLReader ( const Lumen::FStringView InText ) : Scanner( InText )
{
    /* */
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Lumen::Parser::FTOMLReader::Parse ()
{
    FParserValue Root     = FParserValue::MakeObject( FParserLocation{ .Line = 1, .Column = 1 } );
    FParserValue *Current = &Root;

    /**
     * INFO: Parse each line
     */

    while ( true )
    {
        SkipBlanks();
        if ( Scanner.AtEnd() )
        {
            return Root;
        }

        /**
         * INFO: Parse table headers
         */

        if ( Scanner.Peek() == '[' )
        {
            Scanner.Take();
            if ( Scanner.Peek() == '[' )
            {
                return Scanner.Fail( EParseErrorCode::SyntaxError, "TOML arrays of tables ([[...]]) are not supported" );
            }
            LUMEN_EXPECT( Path, ParseKeyPath() );
            if ( not Scanner.Eat( ']' ) )
            {
                return Scanner.Fail( EParseErrorCode::SyntaxError, "expected ']' after table name" );
            }
            LUMEN_EXPECT( Table, Navigate( Root, Path, true ) );
            Current = Table;
        }

        /**
         * INFO: Otherwise, parse a key-value pair
         */

        else
        {
            LUMEN_EXPECT( Path, ParseKeyPath() );
            if ( not Scanner.Eat( '=' ) )
            {
                return Scanner.Fail( EParseErrorCode::SyntaxError, "expected '=' after key" );
            }
            LUMEN_EXPECT( Value, ParseValue( 0 ) );
            LUMEN_TRY_EXPECT_ERROR( InsertKey( *Current, Path, std::move( Value ) ) );
        }

        /**
         * INFO: Then expect End of Line
         */

        if ( not EndOfLine() )
        {
            return Scanner.Fail( EParseErrorCode::SyntaxError, "expected end of line" );
        }
    }
}

/* */

Lumen::Bool Lumen::Parser::FTOMLReader::IsBareKeyChar ( const Lumen::AnsiChar InCharacter )
{
    return IsAsciiIdentifierChar( InCharacter ) or IsDecimalDigit( InCharacter ) or InCharacter == '-';
}

/**
 * Private
 */

void Lumen::Parser::FTOMLReader::SkipBlanks ()
{
    while ( true )
    {
        Scanner.SkipSpaces();
        if ( Scanner.Peek() == '#' )
        {
            SkipComment();
            continue;
        }
        break;
    }
}

/* */

void Lumen::Parser::FTOMLReader::SkipComment ()
{
    if ( Scanner.Peek() == '#' )
    {
        while ( not Scanner.AtEnd() and Scanner.Peek() != '\n' )
        {
            Scanner.Take();
        }
    }
}

/* */

Lumen::Bool Lumen::Parser::FTOMLReader::EndOfLine ()
{
    Scanner.SkipInlineSpaces();
    SkipComment();
    return Scanner.AtEnd() or Scanner.Peek() == '\n' or Scanner.Peek() == '\r';
}

/* */

Lumen::Parser::TParseResult<Lumen::FString> Lumen::Parser::FTOMLReader::ParseLiteralString ()
{
    Scanner.Take();
    FString Out;

    while ( true )
    {
        /**
         * INFO: Check for end of line or string termination
         */

        if ( Scanner.AtEnd() or Scanner.Peek() == '\n' )
        {
            return Scanner.Fail( EParseErrorCode::SyntaxError, "unterminated literal string" );
        }

        /**
         * INFO: Check for string termination
         */

        if ( Scanner.Eat( '\'' ) )
        {
            return Out;
        }
        Out.push_back( Scanner.Take() );
    }
}

/* */

Lumen::Parser::TParseResult<Lumen::FString> Lumen::Parser::FTOMLReader::ParseKeySegment ()
{
    Scanner.SkipInlineSpaces();

    /**
     * INFO: Check for basic (quoted) string
     */

    if ( Scanner.Peek() == '"' )
    {
        return Internal::ReadQuotedString( Scanner, '"' );
    }

    /**
     * INFO: Check for literal string
     */

    if ( Scanner.Peek() == '\'' )
    {
        return ParseLiteralString();
    }

    /**
     * INFO: Start parsing key segment
     */

    const USize Start = Scanner.GetPos();
    while ( IsBareKeyChar( Scanner.Peek() ) )
    {
        Scanner.Take();
    }

    /**
     * INFO: Check if key segment is empty
     */

    if ( Scanner.GetPos() == Start )
    {
        return Scanner.Fail( EParseErrorCode::SyntaxError, "expected a TOML key" );
    }

    return FString( Scanner.Since( Start ) );
}

/* */

Lumen::Parser::TParseResult<Lumen::TVector<Lumen::FString>> Lumen::Parser::FTOMLReader::ParseKeyPath ()
{
    TVector<FString> Path;

    while ( true )
    {
        /**
         * INFO: Parse key segment
         */

        LUMEN_EXPECT( Segment, ParseKeySegment() );
        Path.push_back( std::move( Segment ) );
        Scanner.SkipInlineSpaces();

        /**
         * INFO: Parse key segment separator
         */

        if ( not Scanner.Eat( '.' ) )
        {
            return Path;
        }
    }
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue *>
Lumen::Parser::FTOMLReader::Navigate ( FParserValue &Root, const TVector<FString> &Path, const Bool bInAll )
{
    /**
     * INFO: The last segment names the key to insert; only bInAll (table headers)
     *       descends into it, key-value pairs stop one segment earlier.
     */

    FParserValue *Cursor = &Root;
    const USize Count    = bInAll ? Path.size() : Path.size() - 1;

    /**
     * INFO: Count is the number of segments to navigate
     */

    for ( USize Index = 0; Index < Count; ++Index )
    {
        /**
         * INFO: Navigate to the next segment
         */

        FParserValue *Next = Internal::FindOrCreateObjectMember( *Cursor, Path.at( Index ), Scanner.Loc() );
        if ( Next == nullptr )
        {
            return Scanner.Fail( EParseErrorCode::TypeMismatch,
                                 std::format( "cannot nest '{}' under a non-table value", Path.at( Index ) ) );
        }
        Cursor = Next;
    }

    return Cursor;
}

/* */

Lumen::Parser::TParseResult<void>
Lumen::Parser::FTOMLReader::InsertKey ( FParserValue &Table, const TVector<FString> &Path, FParserValue Value )
{
    LUMEN_EXPECT( Parent, Navigate( Table, Path, false ) );

    if ( Parent->Kind != EValueKind::Object )
    {
        return Scanner.Fail( EParseErrorCode::TypeMismatch,
                             std::format( "cannot nest '{}' under a non-table value", Path.back() ) );
    }

    if ( Parent->HasKey( Path.back() ) )
    {
        return MakeDuplicateKeyFailure( std::format( "duplicate key '{}'", Path.back() ), Scanner.Loc() );
    }

    Parent->Append( Path.back(), std::move( Value ) );
    return {};
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Lumen::Parser::FTOMLReader::ParseValue /**< NOLINT(misc-no-recursion) */
    ( const USize Depth )
{
    Scanner.SkipInlineSpaces();
    if ( Scanner.AtEnd() )
    {
        return Scanner.Fail( EParseErrorCode::SyntaxError, "expected a TOML value" );
    }

    /**
     * INFO: Check if the nesting depth exceeds the maximum allowed depth
     */

    if ( Depth > Internal::MaxDepth )
    {
        return Scanner.Fail( EParseErrorCode::SyntaxError, "maximum nesting depth exceeded" );
    }

    /**
     * INFO: Dispatch on the first character of the value
     */

    const FParserLocation Location = Scanner.Loc();
    const AnsiChar Character       = Scanner.Peek();

    switch ( Character )
    {
    case '"':
        return ParseStringQuoted( Location );
    case '\'':
        return ParseStringLiteral( Location );
    case '[':
        return ParseArray( Location, Depth );
    case '{':
        return ParseInlineTable( Location, Depth );
    default:
        break;
    }

    /**
     * INFO: Bare token is a boolean or number
     */

    return ParseBareToken( Location );
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
Lumen::Parser::FTOMLReader::ParseBareToken ( const FParserLocation InLocation )
{
    const USize Start = Scanner.GetPos();

    /**
     * INFO: Parse tokens
     */

    while ( not Scanner.AtEnd() )
    {
        /**
         * INFO: Stop at whitespace, delimiters, or comments
         */

        const AnsiChar Next = Scanner.Peek();
        if ( IsSpace( Next ) or Next == ',' or Next == ']' or Next == '}' or Next == '#' )
        {
            break;
        }

        Scanner.Take();
    }

    /**
     * INFO: Extract token and classify
     */

    const FStringView Token = Scanner.Since( Start );
    if ( Token.empty() )
    {
        return Scanner.Fail( EParseErrorCode::SyntaxError, "expected a TOML value" );
    }

    return ClassifyToken( Token, InLocation );
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
Lumen::Parser::FTOMLReader::ClassifyToken ( const FStringView Token, const FParserLocation InLocation )
{
    /**
     * INFO: Classify boolean tokens
     */

    if ( Token == "true" )
    {
        return FParserValue::MakeBool( true, InLocation );
    }

    if ( Token == "false" )
    {
        return FParserValue::MakeBool( false, InLocation );
    }

    /**
     * INFO: Classify datetime tokens
     */

    if ( Token.contains( ':' ) or ( Token.size() > 4 and Token.at( 4 ) == '-' ) )
    {
        return Scanner.Fail( EParseErrorCode::SyntaxError, "TOML datetimes are not supported" );
    }

    /**
     * INFO: Classify based integer tokens
     */

    if ( Token.size() > 2 and Token.at( 0 ) == '0' and ( Token.at( 1 ) == 'x' or Token.at( 1 ) == 'o' or Token.at( 1 ) == 'b' ) )
    {
        return ParseInteger( Token, InLocation );
    }

    /**
     * INFO: Strip the underscores before parsing the number
     */

    FString CleanNumber;
    for ( const AnsiChar Character : Token )
    {
        if ( Character != '_' )
        {
            CleanNumber.push_back( Character );
        }
    }

    /**
     * INFO: Strip the sign and check if the number is real (contains a decimal or exponent)
     */

    FStringView Number   = CleanNumber;
    const Bool bNegative = Internal::StripSign( Number );
    if ( Number.empty() )
    {
        return Scanner.Fail( EParseErrorCode::SyntaxError, std::format( "invalid number '{}'", Token ) );
    }

    /**
     * INFO: Parse the magnitude as a decimal integer
     */

    const Bool bReal = IsRealNumber( Number );
    if ( not bReal )
    {
        UInt64 Magnitude; /**< NOLINT(cppcoreguidelines-init-variables) */
        if ( TryParseNumber( Number, Magnitude ) )
        {
            return Internal::MakeSignedInteger( Magnitude, bNegative, InLocation );
        }
        return Scanner.Fail( EParseErrorCode::SyntaxError, std::format( "invalid integer '{}'", Token ) );
    }

    /**
     * INFO: Parse the cleaned token as a real number
     */

    Float64 Real; /**< NOLINT(cppcoreguidelines-init-variables) */
    if ( TryParseNumber( Number, Real ) )
    {
        return FParserValue::MakeFloat( bNegative ? -Real : Real, InLocation );
    }

    return Scanner.Fail( EParseErrorCode::SyntaxError, std::format( "invalid float '{}'", Token ) );
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
Lumen::Parser::FTOMLReader::ParseInteger ( const FStringView Token, const FParserLocation InLocation )
{
    /**
     * INFO: Check the integer base
     */

    Int32 Base = 10;
    switch ( Token.at( 1 ) )
    {
    case 'x':
        Base = 16;
        break;
    case 'o':
        Base = 8;
        break;
    case 'b':
        Base = 2;
        break;
    default:
        Base = 10;
        break;
    }

    FString Digits;

    /**
     * INFO: Extract digits from the token
     */

    for ( USize Index = 2; Index < Token.size(); ++Index )
    {
        if ( Token.at( Index ) != '_' )
        {
            Digits.push_back( Token.at( Index ) );
        }
    }

    UInt64 Magnitude; /**< NOLINT(cppcoreguidelines-init-variables) */
    if ( TryParseNumber( Digits, Magnitude, Base ) )
    {
        return FParserValue::MakeInteger( Magnitude, false, InLocation );
    }

    return Scanner.Fail( EParseErrorCode::SyntaxError, std::format( "invalid based integer '{}'", Token ) );
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
Lumen::Parser::FTOMLReader::ParseStringQuoted ( const FParserLocation InLocation )
{
    LUMEN_EXPECT( String, Internal::ReadQuotedString( Scanner, '"' ) );
    return FParserValue::MakeString( std::move( String ), InLocation );
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
Lumen::Parser::FTOMLReader::ParseStringLiteral ( const FParserLocation InLocation )
{
    LUMEN_EXPECT( String, ParseLiteralString() );
    return FParserValue::MakeString( std::move( String ), InLocation );
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Lumen::Parser::FTOMLReader::ParseArray /**< NOLINT(misc-no-recursion) */
    ( const FParserLocation InLocation, const USize Depth )
{
    Scanner.Take();
    FParserValue Node = FParserValue::MakeArray( InLocation );

    /**
     * INFO: Check for an empty array
     */

    while ( true )
    {
        SkipBlanks();
        if ( Scanner.Eat( ']' ) )
        {
            return Node;
        }
        if ( Scanner.AtEnd() )
        {
            return Scanner.Fail( EParseErrorCode::SyntaxError, "unterminated array" );
        }

        /**
         * INFO: Parse each value in the array
         */

        LUMEN_EXPECT( Child, ParseValue( Depth + 1 ) );
        Node.Items.push_back( std::move( Child ) );
        SkipBlanks();

        /**
         * INFO: Handle the value separator
         */

        if ( Scanner.Eat( ',' ) )
        {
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
    Lumen::Parser::FTOMLReader::ParseInlineTable /**< NOLINT(misc-no-recursion) */
    ( const FParserLocation InLocation, const USize Depth )
{
    /**
     * INFO: Consume the opening brace and create the inline table
     */

    Scanner.Take();
    FParserValue Node = FParserValue::MakeObject( InLocation );
    Scanner.SkipInlineSpaces();

    /**
     * INFO: Check for an empty inline table
     */

    if ( Scanner.Eat( '}' ) )
    {
        return Node;
    }

    /**
     * INFO: Parse key-value pairs until the closing brace
     */

    while ( true )
    {
        /**
         * INFO: Parse the key path
         */

        LUMEN_EXPECT( Path, ParseKeyPath() );
        if ( not Scanner.Eat( '=' ) )
        {
            return Scanner.Fail( EParseErrorCode::SyntaxError, "expected '=' in inline table" );
        }

        /**
         * INFO: Parse the value and insert it into the table
         */

        LUMEN_EXPECT( Child, ParseValue( Depth + 1 ) );
        LUMEN_TRY_EXPECT_ERROR( InsertKey( Node, Path, std::move( Child ) ) );
        Scanner.SkipInlineSpaces();

        /**
         * INFO: Handle the pair separator
         */

        if ( Scanner.Eat( ',' ) )
        {
            Scanner.SkipInlineSpaces();
            if ( Scanner.Peek() == '}' )
            {
                return Scanner.Fail( EParseErrorCode::SyntaxError, "trailing comma in inline table" );
            }
            continue;
        }

        /**
         * INFO: Check for the closing brace
         */

        if ( Scanner.Eat( '}' ) )
        {
            return Node;
        }
        return Scanner.Fail( EParseErrorCode::SyntaxError, "expected ',' or '}' in inline table" );
    }
}

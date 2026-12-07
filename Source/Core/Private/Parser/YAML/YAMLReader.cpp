/**
 * @file YAMLReader.cpp
 * @brief YAML configuration-subset reader implementation.
 */

#include <Parser/YAML/YAMLReader.hpp>

#include <Parser/ParserScanner.hpp>

#include <cmath>
#include <format>
#include <limits>

/**
 * Private
 */

namespace
{

/** @brief 1-based line location with an unknown column. */
Lumen::Parser::FParserLocation LineLoc ( const Lumen::USize InLine )
{
    return { .Line = static_cast<Lumen::UInt32>( InLine ), .Column = 0 };
}

/* */

/**
 * @brief Index of the first character outside quotes matching InPredicate, or npos.
 *        Tracks "..." (backslash escapes) and '...' (doubled-quote escape).
 */
template <typename TPredicate> Lumen::USize FindOutsideQuotes ( const Lumen::FStringView InContent, TPredicate &&InPredicate )
{
    Lumen::Bool bInSingle = false;
    Lumen::Bool bInDouble = false;

    for ( Lumen::USize Index = 0; Index < InContent.size(); ++Index )
    {
        const Lumen::AnsiChar Character = InContent.at( Index );

        /**
         * INFO: Inside a double-quoted span, backslash escapes the next character
         */

        if ( bInDouble )
        {
            if ( Character == '\\' )
            {
                ++Index;
            }
            else if ( Character == '"' )
            {
                bInDouble = false;
            }
        }

        /**
         * INFO: Inside a single-quoted span, a doubled quote is an escaped quote
         */

        else if ( bInSingle )
        {
            if ( Character == '\'' )
            {
                if ( Index + 1 < InContent.size() and InContent.at( Index + 1 ) == '\'' )
                {
                    ++Index;
                }
                else
                {
                    bInSingle = false;
                }
            }
        }

        /**
         * INFO: Outside quotes, open a span or test the predicate
         */

        else
        {
            if ( Character == '"' )
            {
                bInDouble = true;
            }
            else if ( Character == '\'' )
            {
                bInSingle = true;
            }
            else if ( InPredicate( InContent, Index ) )
            {
                return Index;
            }
        }
    }
    return Lumen::FStringView::npos;
}

/* */

/** @brief Cuts a '#' comment outside quotes (a '#' needs a preceding space or line start). */
Lumen::FStringView StripComment ( const Lumen::FStringView InContent )
{
    const Lumen::USize Index = FindOutsideQuotes( InContent, [] ( const Lumen::FStringView Text, const Lumen::USize Position )
    {
        return Text.at( Position ) == '#' and ( Position == 0 or Lumen::IsBlank( Text.at( Position - 1 ) ) );
    } );
    return Index == Lumen::FStringView::npos ? InContent : InContent.substr( 0, Index );
}

/* */

/** @brief Splits into indentation-tagged lines; "- Rest" expands to a dash line + a deeper line. */
Lumen::Parser::TParseResult<Lumen::TVector<Lumen::Parser::Internal::FYAMLLine>> LoadLines ( const Lumen::FStringView InText )
{
    Lumen::TVector<Lumen::Parser::Internal::FYAMLLine> Lines;
    Lumen::USize LineNumber = 0;
    Lumen::USize Position   = 0;

    while ( Position <= InText.size() )
    {
        /**
         * INFO: Extract the raw line, without its line ending
         */

        Lumen::USize End        = InText.find( '\n', Position );
        const Lumen::Bool bLast = End == Lumen::FStringView::npos;
        if ( bLast )
        {
            End = InText.size();
        }
        Lumen::FStringView Raw = InText.substr( Position, End - Position );
        Position               = End + 1;
        ++LineNumber;
        if ( not Raw.empty() and Raw.back() == '\r' )
        {
            Raw.remove_suffix( 1 );
        }

        /**
         * INFO: Measure the indentation; tabs are forbidden there
         */

        Lumen::USize Indent = 0;
        while ( Indent < Raw.size() and Raw.at( Indent ) == ' ' )
        {
            ++Indent;
        }
        if ( Indent < Raw.size() and Raw.at( Indent ) == '\t' )
        {
            return Lumen::Parser::MakeSyntaxError( "tabs are not allowed in YAML indentation",
                                                   Lumen::Parser::FParserLocation{
                                                       .Line   = static_cast<Lumen::UInt32>( LineNumber ),
                                                       .Column = static_cast<Lumen::UInt32>( Indent + 1 ),
                                                   } );
        }

        /**
         * INFO: Strip the comment and skip blank lines
         */

        Lumen::FStringView Content = Lumen::TrimBlanks( StripComment( Raw.substr( Indent ) ) );
        if ( not Content.empty() )
        {
            /**
             * INFO: Expand "- Rest" into a dash line plus a deeper content line
             */

            while ( Content == "-" or Content.starts_with( "- " ) )
            {
                Lines.push_back( { .Indent = Indent, .Content = "-", .Number = LineNumber } );
                if ( Content == "-" )
                {
                    Content = {};
                    break;
                }
                Lumen::USize Skip = 1;
                while ( Skip < Content.size() and Content.at( Skip ) == ' ' )
                {
                    ++Skip;
                }
                Indent += Skip;
                Content = Content.substr( Skip );
            }
            if ( not Content.empty() )
            {
                Lines.push_back( { .Indent = Indent, .Content = Content, .Number = LineNumber } );
            }
        }
        if ( bLast )
        {
            break;
        }
    }
    return Lines;
}

/* */

/** @brief Finds a mapping ':' outside quotes, followed by a space or end of content. */
Lumen::Bool FindMappingColon ( const Lumen::FStringView InContent, Lumen::USize &OutPosition )
{
    OutPosition = FindOutsideQuotes( InContent, [] ( const Lumen::FStringView Text, const Lumen::USize Position )
    {
        return Text.at( Position ) == ':' and ( Position + 1 == Text.size() or Lumen::IsBlank( Text.at( Position + 1 ) ) );
    } );
    return OutPosition != Lumen::FStringView::npos;
}

/* */

/** @brief Reads a single-quoted scalar; a doubled quote is an escaped quote. */
Lumen::Parser::TParseResult<Lumen::FString> ReadSingleQuoted ( Lumen::Parser::Internal::FParserScanner &InScanner )
{
    InScanner.Take();
    Lumen::FString Out;

    while ( true )
    {
        /**
         * INFO: Check for end of input or string termination
         */

        if ( InScanner.AtEnd() )
        {
            return InScanner.Fail( Lumen::Parser::EParseErrorCode::SyntaxError, "unterminated single-quoted string" );
        }
        if ( InScanner.Peek() == '\'' )
        {
            InScanner.Take();
            if ( InScanner.Eat( '\'' ) )
            {
                Out.push_back( '\'' );
                continue;
            }
            return Out;
        }
        Out.push_back( InScanner.Take() );
    }
}

/* */

/** @brief Reads a quoted scalar with the reader matching InQuote ('"' backslash escapes, ''' doubling). */
Lumen::Parser::TParseResult<Lumen::FString> ReadQuoted ( Lumen::Parser::Internal::FParserScanner &InScanner,
                                                         const Lumen::AnsiChar InQuote )
{
    return InQuote == '"' ? Lumen::Parser::Internal::ReadQuotedString( InScanner, '"' ) : ReadSingleQuoted( InScanner );
}

} // namespace

/**
 * Public
 */

Lumen::Parser::FYAMLReader::FYAMLReader ( const Lumen::FStringView InText ) : Text( InText )
{
    /* */
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Lumen::Parser::FYAMLReader::Parse ()
{
    Index = 0;
    LUMEN_EXPECT( ParsedLines, LoadLines( Text ) );
    Lines = std::move( ParsedLines );

    /**
     * INFO: An empty document parses as null; a leading '---' document marker is skipped
     */

    if ( Lines.empty() )
    {
        return FParserValue::MakeNull();
    }
    if ( Lines.front().Content == "---" )
    {
        Index = 1;
    }
    if ( Index >= Lines.size() )
    {
        return FParserValue::MakeNull();
    }

    /**
     * INFO: Parse the single root block, then reject any leftover line
     */

    LUMEN_EXPECT( Root, ParseBlock( Lines.at( Index ).Indent, 0 ) );
    if ( Index != Lines.size() )
    {
        return MakeSyntaxError( "unexpected indentation or content", LineLoc( Lines.at( Index ).Number ) );
    }
    return Root;
}

/* */

Lumen::Parser::FParserValue Lumen::Parser::FYAMLReader::ClassifyPlain ( const FStringView InText, const USize InLine )
{
    const FParserLocation Location = LineLoc( InLine );
    const FStringView Value        = TrimBlanks( InText );

    /**
     * INFO: Classify null tokens
     */

    if ( Value.empty() or Value == "~" )
    {
        return FParserValue::MakeNull( Location );
    }
    if ( EqualsIgnoreCase( Value, "null" ) )
    {
        return FParserValue::MakeNull( Location );
    }

    /**
     * INFO: Classify boolean tokens
     */

    if ( EqualsIgnoreCase( Value, "true" ) )
    {
        return FParserValue::MakeBool( true, Location );
    }
    if ( EqualsIgnoreCase( Value, "false" ) )
    {
        return FParserValue::MakeBool( false, Location );
    }

    /**
     * INFO: Classify infinity and NaN tokens
     */

    if ( EqualsIgnoreCase( Value, ".inf" ) or EqualsIgnoreCase( Value, "+.inf" ) )
    {
        return FParserValue::MakeFloat( HUGE_VAL, Location );
    }
    if ( EqualsIgnoreCase( Value, "-.inf" ) )
    {
        return FParserValue::MakeFloat( -HUGE_VAL, Location );
    }
    if ( EqualsIgnoreCase( Value, ".nan" ) )
    {
        return FParserValue::MakeFloat( std::numeric_limits<Float64>::quiet_NaN(), Location );
    }

    /**
     * INFO: Classify hexadecimal integer tokens
     */

    if ( Value.starts_with( "0x" ) or Value.starts_with( "0X" ) )
    {
        UInt64 Magnitude; /**< NOLINT(cppcoreguidelines-init-variables) */
        if ( TryParseNumber( Value.substr( 2 ), Magnitude, 16 ) )
        {
            return FParserValue::MakeInteger( Magnitude, false, Location );
        }
    }

    /**
     * INFO: Strip the sign and parse the magnitude as a decimal integer
     */

    FStringView Number   = Value;
    const Bool bNegative = Internal::StripSign( Number );
    UInt64 Magnitude; /**< NOLINT(cppcoreguidelines-init-variables) */
    if ( TryParseNumber( Number, Magnitude ) )
    {
        return Internal::MakeSignedInteger( Magnitude, bNegative, Location );
    }

    /**
     * INFO: Parse the token as a real number
     */

    Float64 Real; /**< NOLINT(cppcoreguidelines-init-variables) */
    if ( TryParseNumber( Value, Real ) )
    {
        return FParserValue::MakeFloat( Real, Location );
    }

    /**
     * INFO: Anything else stays a plain string
     */

    return FParserValue::MakeString( FString( Value ), Location );
}

/**
 * Private
 */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Lumen::Parser::FYAMLReader::ParseBlock /**< NOLINT(misc-no-recursion) */
    ( const USize Indent, const USize Depth )
{
    /**
     * INFO: Check if the nesting depth exceeds the maximum allowed depth
     */

    if ( Depth > Internal::MaxDepth )
    {
        return MakeSyntaxError( "maximum nesting depth exceeded", LineLoc( Lines.at( Index ).Number ) );
    }

    /**
     * INFO: A missing or shallower line means the block is empty: parse as null
     */

    if ( Index >= Lines.size() or Lines.at( Index ).Indent < Indent )
    {
        return FParserValue::MakeNull();
    }

    /**
     * INFO: Dispatch on the shape of the first line: sequence, mapping or single value
     */

    const Internal::FYAMLLine First = Lines.at( Index );
    if ( First.Content == "-" )
    {
        return ParseSequence( First.Indent, Depth );
    }

    USize Colon; /**< NOLINT(cppcoreguidelines-init-variables) */
    if ( FindMappingColon( First.Content, Colon ) )
    {
        return ParseMapping( First.Indent, Depth );
    }

    /**
     * INFO: Otherwise the block is a single inline value
     */

    LUMEN_EXPECT( Value, ParseInline( First.Content, First.Number, Depth ) );
    ++Index;
    return Value;
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
    Lumen::Parser::FYAMLReader::ParseSequence /**< NOLINT(misc-no-recursion) */ ( const USize BlockIndent, const USize Depth )
{
    FParserValue Node = FParserValue::MakeArray( LineLoc( Lines.at( Index ).Number ) );

    /**
     * INFO: Parse each dash line at the block indent
     */

    while ( Index < Lines.size() and Lines.at( Index ).Indent == BlockIndent and Lines.at( Index ).Content == "-" )
    {
        const USize DashLine = Lines.at( Index ).Number;
        ++Index;

        /**
         * INFO: A deeper line is the item's nested block; otherwise the item is null
         */

        FParserValue Child = FParserValue::MakeNull( LineLoc( DashLine ) );
        if ( Index < Lines.size() and Lines.at( Index ).Indent > BlockIndent )
        {
            LUMEN_EXPECT( Value, ParseBlock( Lines.at( Index ).Indent, Depth + 1 ) );
            Child = std::move( Value );
        }
        Node.Items.push_back( std::move( Child ) );
    }
    return Node;
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
    Lumen::Parser::FYAMLReader::ParseMapping /**< NOLINT(misc-no-recursion) */ ( const USize BlockIndent, const USize Depth )
{
    FParserValue Node = FParserValue::MakeObject( LineLoc( Lines.at( Index ).Number ) );

    /**
     * INFO: Parse each "Key: value" line at the block indent
     */

    while ( Index < Lines.size() and Lines.at( Index ).Indent == BlockIndent and Lines.at( Index ).Content != "-" )
    {
        const Internal::FYAMLLine Line = Lines.at( Index );

        /**
         * INFO: Document markers end the subset: only one document is supported
         */

        if ( Line.Content == "---" or Line.Content == "..." )
        {
            return MakeSyntaxError( "multi-document YAML is not supported", LineLoc( Line.Number ) );
        }

        /**
         * INFO: Split the line at its mapping colon and parse the key
         */

        USize Colon; /**< NOLINT(cppcoreguidelines-init-variables) */
        if ( not FindMappingColon( Line.Content, Colon ) )
        {
            return MakeSyntaxError( "expected 'Key: value'", LineLoc( Line.Number ) );
        }
        LUMEN_EXPECT( Key, ParseKey( TrimBlanks( Line.Content.substr( 0, Colon ) ), Line.Number ) );
        if ( Key.empty() )
        {
            return MakeSyntaxError( "empty mapping key", LineLoc( Line.Number ) );
        }
        if ( Node.HasKey( Key ) )
        {
            return MakeDuplicateKeyFailure( std::format( "duplicate key '{}'", Key ), LineLoc( Line.Number ) );
        }

        /**
         * INFO: The rest of the line is the value; otherwise a deeper (or dash) line is a nested block
         */

        const FStringView Rest = TrimBlanks( Line.Content.substr( Colon + 1 ) );
        ++Index;
        FParserValue Child = FParserValue::MakeNull( LineLoc( Line.Number ) );
        if ( not Rest.empty() )
        {
            LUMEN_EXPECT( Value, ParseInline( Rest, Line.Number, Depth + 1 ) );
            Child = std::move( Value );
        }
        else if ( Index < Lines.size() and ( Lines.at( Index ).Indent > BlockIndent or
                                             ( Lines.at( Index ).Indent == BlockIndent and Lines.at( Index ).Content == "-" ) ) )
        {
            LUMEN_EXPECT( Value, ParseBlock( Lines.at( Index ).Indent, Depth + 1 ) );
            Child = std::move( Value );
        }
        Node.Append( std::move( Key ), std::move( Child ) );
    }
    return Node;
}

/* */

Lumen::Parser::TParseResult<Lumen::FString>
    Lumen::Parser::FYAMLReader::ParseKey /**< NOLINT(readability-convert-member-functions-to-static) */
    ( const FStringView InKey, const USize InLine )
{
    /**
     * INFO: A quoted key is unescaped, then must consume the whole token
     */

    if ( InKey.starts_with( '"' ) or InKey.starts_with( '\'' ) )
    {
        Internal::FParserScanner Scanner( InKey, InLine );
        TParseResult<FString> Key = ReadQuoted( Scanner, InKey.front() );
        if ( not Key )
        {
            return ForwardFailure( Key );
        }
        Scanner.SkipInlineSpaces();
        if ( not Scanner.AtEnd() )
        {
            return Scanner.Fail( EParseErrorCode::SyntaxError, "unexpected text after quoted key" );
        }
        return Key;
    }

    /**
     * INFO: A plain key is taken verbatim
     */

    return FString( InKey );
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
    Lumen::Parser::FYAMLReader::ParseInline /**< NOLINT(misc-no-recursion) */ ( const FStringView InContent,
                                                                                const USize InLine,
                                                                                const USize Depth )
{
    /**
     * INFO: Check if the nesting depth exceeds the maximum allowed depth
     */

    if ( Depth > Internal::MaxDepth )
    {
        return MakeSyntaxError( "maximum nesting depth exceeded", LineLoc( InLine ) );
    }

    /**
     * INFO: Dispatch on the first character of the value
     */

    const AnsiChar First = InContent.front();

    /**
     * INFO: A flow collection must consume the whole content
     */

    if ( First == '[' or First == '{' )
    {
        Internal::FParserScanner Scanner( InContent, InLine );
        LUMEN_EXPECT( Value, ParseFlow( Scanner, Depth + 1 ) );
        Scanner.SkipInlineSpaces();
        if ( not Scanner.AtEnd() )
        {
            return Scanner.Fail( EParseErrorCode::SyntaxError, "unexpected text after flow collection" );
        }
        return Value;
    }

    /**
     * INFO: A quoted scalar must consume the whole content
     */

    if ( First == '"' or First == '\'' )
    {
        return ParseQuotedScalar( InContent, InLine, First );
    }

    /**
     * INFO: Block scalars, anchors, aliases and tags are outside the subset
     */

    if ( First == '|' or First == '>' )
    {
        return MakeSyntaxError( "YAML block scalars (|, >) are not supported", LineLoc( InLine ) );
    }
    if ( First == '&' or First == '*' or First == '!' )
    {
        return MakeSyntaxError( "YAML anchors, aliases and tags are not supported", LineLoc( InLine ) );
    }

    /**
     * INFO: Otherwise the value is a plain scalar
     */

    return ClassifyPlain( InContent, InLine );
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
    Lumen::Parser::FYAMLReader::ParseFlow /**< NOLINT(misc-no-recursion) */ ( Internal::FParserScanner &InScanner,
                                                                              const USize Depth )
{
    /**
     * INFO: Check if the nesting depth exceeds the maximum allowed depth
     */

    if ( Depth > Internal::MaxDepth )
    {
        return InScanner.Fail( EParseErrorCode::SyntaxError, "maximum nesting depth exceeded" );
    }

    /**
     * INFO: Parse a flow sequence: values separated by ','
     */

    InScanner.SkipInlineSpaces();
    const FParserLocation Location = InScanner.Loc();
    if ( InScanner.Eat( '[' ) )
    {
        FParserValue Node = FParserValue::MakeArray( Location );
        InScanner.SkipInlineSpaces();
        if ( InScanner.Eat( ']' ) )
        {
            return Node;
        }
        while ( true )
        {
            /**
             * INFO: Parse each value in the sequence
             */

            LUMEN_EXPECT( Value, ParseFlowValue( InScanner, Depth + 1 ) );
            Node.Items.push_back( std::move( Value ) );
            InScanner.SkipInlineSpaces();

            /**
             * INFO: Handle the value separator
             */

            if ( InScanner.Eat( ',' ) )
            {
                InScanner.SkipInlineSpaces();
                if ( InScanner.Eat( ']' ) )
                {
                    return Node;
                }
                continue;
            }
            if ( InScanner.Eat( ']' ) )
            {
                return Node;
            }
            return InScanner.Fail( EParseErrorCode::SyntaxError, "expected ',' or ']' in flow sequence" );
        }
    }

    /**
     * INFO: Parse a flow mapping: "Key: Value" pairs separated by ','
     */

    if ( InScanner.Eat( '{' ) )
    {
        FParserValue Node = FParserValue::MakeObject( Location );
        InScanner.SkipInlineSpaces();
        if ( InScanner.Eat( '}' ) )
        {
            return Node;
        }
        while ( true )
        {
            /**
             * INFO: Parse the key and its ':'
             */

            InScanner.SkipInlineSpaces();
            LUMEN_EXPECT( Key, ParseFlowKey( InScanner ) );
            InScanner.SkipInlineSpaces();
            if ( not InScanner.Eat( ':' ) )
            {
                return InScanner.Fail( EParseErrorCode::SyntaxError, "expected ':' in flow mapping" );
            }

            /**
             * INFO: Parse the value and reject duplicate keys
             */

            LUMEN_EXPECT( Value, ParseFlowValue( InScanner, Depth + 1 ) );
            if ( Node.HasKey( Key ) )
            {
                return InScanner.Fail( EParseErrorCode::DuplicateKey, std::format( "duplicate key '{}'", Key ) );
            }
            Node.Append( std::move( Key ), std::move( Value ) );
            InScanner.SkipInlineSpaces();

            /**
             * INFO: Handle the pair separator
             */

            if ( InScanner.Eat( ',' ) )
            {
                InScanner.SkipInlineSpaces();
                if ( InScanner.Eat( '}' ) )
                {
                    return Node;
                }
                continue;
            }
            if ( InScanner.Eat( '}' ) )
            {
                return Node;
            }
            return InScanner.Fail( EParseErrorCode::SyntaxError, "expected ',' or '}' in flow mapping" );
        }
    }

    /**
     * INFO: Otherwise the flow content is a single value
     */

    return ParseFlowValue( InScanner, Depth );
}

/* */

Lumen::Parser::TParseResult<Lumen::FString>
    Lumen::Parser::FYAMLReader::ParseFlowKey /**< NOLINT(readability-convert-member-functions-to-static) */
    ( Internal::FParserScanner &InScanner )
{
    /**
     * INFO: A quoted key is unescaped
     */

    if ( InScanner.Peek() == '"' or InScanner.Peek() == '\'' )
    {
        return ReadQuoted( InScanner, InScanner.Peek() );
    }

    /**
     * INFO: A plain key runs up to the next ':', ',' or closing bracket
     */

    FString Out;
    while ( not InScanner.AtEnd() and InScanner.Peek() != ':' and InScanner.Peek() != ',' and InScanner.Peek() != '}' and
            InScanner.Peek() != ']' )
    {
        Out.push_back( InScanner.Take() );
    }
    const FStringView Key = TrimBlanks( Out );
    if ( Key.empty() )
    {
        return InScanner.Fail( EParseErrorCode::SyntaxError, "empty flow mapping key" );
    }
    return FString( Key );
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
    Lumen::Parser::FYAMLReader::ParseFlowValue /**< NOLINT(misc-no-recursion) */ ( Internal::FParserScanner &InScanner,
                                                                                   const USize Depth )
{
    InScanner.SkipInlineSpaces();
    if ( InScanner.AtEnd() )
    {
        return InScanner.Fail( EParseErrorCode::SyntaxError, "unexpected end of flow collection" );
    }

    /**
     * INFO: Dispatch on the first character of the value
     */

    const AnsiChar First = InScanner.Peek();
    if ( First == '[' or First == '{' )
    {
        return ParseFlow( InScanner, Depth + 1 );
    }
    if ( First == '"' or First == '\'' )
    {
        TParseResult<FString> Scalar = ReadQuoted( InScanner, First );
        if ( not Scalar )
        {
            return ForwardFailure( Scalar );
        }
        return FParserValue::MakeString( std::move( *Scalar ), InScanner.Loc() );
    }

    /**
     * INFO: Anchors, aliases and tags are outside the subset
     */

    if ( First == '&' or First == '*' or First == '!' )
    {
        return InScanner.Fail( EParseErrorCode::SyntaxError, "YAML anchors, aliases and tags are not supported" );
    }

    /**
     * INFO: A plain scalar runs up to the next ',' or closing bracket
     */

    FString Out;
    while ( not InScanner.AtEnd() and InScanner.Peek() != ',' and InScanner.Peek() != ']' and InScanner.Peek() != '}' )
    {
        Out.push_back( InScanner.Take() );
    }
    return ClassifyPlain( Out, InScanner.Loc().Line );
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
    Lumen::Parser::FYAMLReader::ParseQuotedScalar /**< NOLINT(readability-convert-member-functions-to-static) */
    ( const FStringView InContent, const USize InLine, const AnsiChar InQuote )
{
    Internal::FParserScanner Scanner( InContent, InLine );
    TParseResult<FString> Scalar = ReadQuoted( Scanner, InQuote );

    if ( not Scalar )
    {
        return ForwardFailure( Scalar );
    }

    Scanner.SkipInlineSpaces();

    if ( not Scanner.AtEnd() )
    {
        return Scanner.Fail( EParseErrorCode::SyntaxError, "unexpected text after quoted scalar" );
    }

    return FParserValue::MakeString( std::move( *Scalar ), LineLoc( InLine ) );
}

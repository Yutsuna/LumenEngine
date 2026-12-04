/**
 * @file ParserCommandLine.cpp
 * @brief Command-line arguments to FParserValue tree.
 */

#include <Parser/ParserCommandLine.hpp>
#include <Parser/ParserScanner.hpp>

#include <String/StringUtils.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/**
 * @struct FParserCommandLineAssignment
 * @brief Result of splitting 'Key=Value' (or bare 'Key' -> Value="true").
 */
struct FParserCommandLineAssignment
{
    Lumen::FStringView Key;
    Lumen::FStringView Value;
};

/* */

Lumen::Parser::TParseResult<FParserCommandLineAssignment> ParseAssignment ( const Lumen::FStringView InBody )
{
    FParserCommandLineAssignment Out;

    /**
     * INFO: Parse the '=' to split key/value.
     */

    const Lumen::USize Equals = InBody.find( '=' );

    /**
     * INFO: Split key/value by '=' if present
     */

    if ( Equals != Lumen::FStringView::npos )
    {
        Out.Key   = InBody.substr( 0, Equals );
        Out.Value = InBody.substr( Equals + 1 );
    }

    /**
     * INFO: Otherwise use bare key with "true" as value.
     */

    else
    {
        Out.Key   = InBody;
        Out.Value = "true";
    }

    if ( Out.Key.empty() )
    {
        return Lumen::Parser::ParseFailure( Lumen::Parser::EParseErrorCode::SyntaxError,
                                            std::format( "empty option name in '--{}'", InBody ) );
    }

    return Out;
}

/* */

Lumen::Parser::TParseResult<void>
AssignPath ( Lumen::Parser::FParserValue &InRoot, const Lumen::FStringView InKey, const Lumen::FStringView InValue )
{
    Lumen::Parser::FParserValue *Cursor = &InRoot;
    Lumen::USize Start                  = 0;

    while ( true )
    {

        /**
         * INFO: Extract the next path segment from the key.
         */
        const Lumen::USize Dot        = InKey.find( '.', Start );
        const Lumen::Bool bLast       = Dot == Lumen::FStringView::npos;
        const Lumen::FStringView Part = InKey.substr( Start, bLast ? Lumen::FStringView::npos : Dot - Start );

        if ( Part.empty() )
        {
            return Lumen::Parser::MakeSyntaxError( std::format( "empty path segment in '--{}'", InKey ) );
        }

        if ( Cursor->Kind != Lumen::Parser::EValueKind::Object )
        {
            return Lumen::Parser::MakeTypeMismatchFailure( std::format( "cannot nest '{}' under a scalar option", Part ) );
        }

        /**
         * INFO: If this is the last path segment, assign the value to the cursor.
         */

        if ( bLast )
        {
            Lumen::Parser::FParserValue *Existing = Cursor->Find( Part );
            if ( Existing != nullptr )
            {
                /**
                 * INFO: Last one wins
                 */

                *Existing = Lumen::Parser::FParserValue::MakeString( Lumen::FString( InValue ) );
            }

            else
            {
                Cursor->Append( Lumen::FString( Part ), Lumen::Parser::FParserValue::MakeString( Lumen::FString( InValue ) ) );
            }
            return {};
        }

        /**
         * INFO: Otherwise, create or find the next object member.
         */

        Lumen::Parser::FParserValue *Next = Lumen::Parser::Internal::FindOrCreateObjectMember( *Cursor, Part, {} );
        if ( Next == nullptr )
        {
            return Lumen::Parser::MakeTypeMismatchFailure( std::format( "cannot nest '{}' under a scalar option", Part ) );
        }

        Cursor = Next;
        Start  = Dot + 1;
    }
}

/* */

Lumen::Parser::TParseResult<void> ParseCommandLine ( const Lumen::AnsiChar *const Arg, Lumen::Parser::FParserValue &Root )
{
    const Lumen::FStringView Argument = ( Arg != nullptr ) ? Arg : Lumen::FStringView();

    if ( not Argument.starts_with( "--" ) or Argument.size() <= 2 )
    {
        return Lumen::Parser::MakeSyntaxError( std::format( "expected '--Section.Field=Value', got '{}'", Argument ) );
    }

    LUMEN_EXPECT( Assignment, ParseAssignment( Lumen::StripDashes( Argument ) ) );
    return AssignPath( Root, Assignment.Key, Assignment.Value );
}

} // namespace

/**
 * Public
 */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Lumen::Parser::ReadCommandLine ( const Int32 Argc,
                                                                                          const AnsiChar *Argv[] )
{
    FParserValue Root = FParserValue::MakeObject();

    for ( Int32 Index = 1; Index < Argc; ++Index )
    {
        LUMEN_EXPECT( Result, ParseCommandLine( Argv[Index], Root ) );
    }
    return Root;
}

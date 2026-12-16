/**
 * @file ParserPath.cpp
 * @brief Dotted paths and "Key=Value" assignments over a FParserValue tree.
 */

#include <Parser/ParserPath.hpp>
#include <Parser/ParserScanner.hpp>

#include <format>
#include <utility>

/**
 * Private
 */

namespace
{

/** @brief Returns true if the dotted path has an empty segment (starts/ends with '.' or contains ".."). */
inline Lumen::Bool HasEmptySegment ( const Lumen::FStringView InDottedPath ) noexcept
{
    return InDottedPath.empty() or InDottedPath.starts_with( '.' ) or InDottedPath.ends_with( '.' ) or
           InDottedPath.contains( ".." );
}

/* */

/** @brief Removes and returns the leading segment of a dotted path, consuming its separator. */
inline Lumen::FStringView TakeSegment ( Lumen::FStringView &InOutRest ) noexcept
{
    const Lumen::USize Dot           = InOutRest.find( '.' );
    const Lumen::FStringView Segment = InOutRest.substr( 0, Dot );

    InOutRest.remove_prefix( Dot == Lumen::FStringView::npos ? InOutRest.size() : Dot + 1 );
    return Segment;
}

} // namespace

/**
 * Public
 */

const Lumen::Parser::FParserValue *Lumen::Parser::FindPath ( const FParserValue &InRoot, const FStringView InDottedPath ) noexcept
{
    if ( HasEmptySegment( InDottedPath ) )
    {
        return nullptr;
    }

    const FParserValue *Cursor = &InRoot;
    FStringView Rest           = InDottedPath;

    while ( Cursor != nullptr and not Rest.empty() )
    {
        Cursor = Cursor->Find( TakeSegment( Rest ) );
    }
    return Cursor;
}

/* */

Lumen::Parser::TParseResult<void>
Lumen::Parser::AssignPath ( FParserValue &InOutRoot, const FStringView InDottedPath, FParserValue InValue ) noexcept
{
    if ( HasEmptySegment( InDottedPath ) )
    {
        return MakeSyntaxError( std::format( "empty path segment in '{}'", InDottedPath ) );
    }

    FParserValue *Cursor = &InOutRoot;
    FStringView Rest     = InDottedPath;
    FStringView Segment  = TakeSegment( Rest );

    /**
     * INFO: A type mismatch can only hit a pre-existing node (created ones are objects), and every
     * pre-existing node is crossed before the first creation: a failure never mutates the tree.
     */

    while ( true )
    {
        if ( Cursor->Kind != EValueKind::Object )
        {
            return MakeTypeMismatchFailure(
                std::format( "cannot nest '{}' under a non-object value in '{}'", Segment, InDottedPath ) );
        }

        if ( Rest.empty() )
        {
            break;
        }

        Cursor  = Internal::FindOrCreateObjectMember( *Cursor, Segment, {} );
        Segment = TakeSegment( Rest );
    }

    if ( FParserValue *Existing = Cursor->Find( Segment ) )
    {
        *Existing = std::move( InValue );
    }
    else
    {
        Cursor->Append( FString( Segment ), std::move( InValue ) );
    }
    return {};
}

/* */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue>
Lumen::Parser::ReadAssignments ( const TSpan<const FStringView> InTokens ) noexcept
{
    FParserValue Root = FParserValue::MakeObject();

    for ( const FStringView Token : InTokens )
    {
        const USize Equals    = Token.find( '=' );
        const FStringView Key = Token.substr( 0, Equals );

        if ( Key.empty() )
        {
            return MakeSyntaxError( std::format( "empty option name in '{}'", Token ) );
        }

        const FStringView Value = Equals == FStringView::npos ? FStringView( "true" ) : Token.substr( Equals + 1 );

        LUMEN_TRY( AssignPath( Root, Key, FParserValue::MakeString( FString( Value ) ) ) );
    }
    return Root;
}

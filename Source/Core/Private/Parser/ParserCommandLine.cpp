/**
 * @file ParserCommandLine.cpp
 * @brief Command-line arguments to FParserValue tree.
 */

#include <Parser/ParserCommandLine.hpp>
#include <Parser/ParserPath.hpp>

#include <String/StringUtils.hpp>

#include <Templates/Vector.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief Validates the "--" prefix and returns the assignment token behind it. */
Lumen::Parser::TParseResult<Lumen::FStringView> ReadOptionToken ( const Lumen::AnsiChar *const InArgument ) noexcept
{
    const Lumen::FStringView Argument = ( InArgument != nullptr ) ? InArgument : Lumen::FStringView();

    if ( not Argument.starts_with( "--" ) or Argument.size() <= 2 )
    {
        return Lumen::Parser::MakeSyntaxError( std::format( "expected '--Section.Field=Value', got '{}'", Argument ) );
    }

    return Lumen::StripDashes( Argument );
}

} // namespace

/**
 * Public
 */

Lumen::Parser::TParseResult<Lumen::Parser::FParserValue> Lumen::Parser::ReadCommandLine ( const Int32 Argc,
                                                                                          const AnsiChar *Argv[] )
{
    TVector<FStringView> Tokens;

    for ( Int32 Index = 1; Index < Argc; ++Index )
    {
        LUMEN_EXPECT( Token, ReadOptionToken( Argv[Index] ) );
        Tokens.push_back( Token );
    }
    return ReadAssignments( Tokens );
}

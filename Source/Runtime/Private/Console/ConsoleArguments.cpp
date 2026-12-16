/**
 * @file ConsoleArguments.cpp
 * @brief Console argument tokens to a document.
 */

#include <Console/ConsoleArguments.hpp>

#include <Algo/Any.hpp>
#include <Algo/Find.hpp>
#include <Algo/ForEach.hpp>

#include <Parser/ParserPath.hpp>

#include <String/StringUtils.hpp>

#include <Templates/Vector.hpp>

#include <format>

/**
 * Private
 */

namespace
{

/** @brief Whether InText is a "Key=Value" token whose key is a dotted identifier. */
[[nodiscard]] Lumen::Bool IsNamedArgument ( const Lumen::FStringView InText ) noexcept
{
    const Lumen::USize Equals = InText.find( '=' );
    if ( Equals == Lumen::FStringView::npos or Equals == 0ULL )
    {
        return false;
    }
    return not Lumen::Algo::AnyOf( InText.substr( 0ULL, Equals ), [] ( const Lumen::AnsiChar InCharacter ) noexcept -> Lumen::Bool
    {
        const Lumen::Bool bIdentifier = ( InCharacter >= 'a' and InCharacter <= 'z' ) or
                                        ( InCharacter >= 'A' and InCharacter <= 'Z' ) or
                                        ( InCharacter >= '0' and InCharacter <= '9' ) or InCharacter == '_' or InCharacter == '.';
        return not bIdentifier;
    } );
}

/* */

[[nodiscard]] Lumen::TUnexpected<Lumen::Script::FScriptError> RefuseArguments ( Lumen::FString InMessage ) noexcept
{
    return Lumen::MakeUnexpected( Lumen::Script::FScriptError{ .Code    = Lumen::Script::EScriptErrorCode::InvalidArguments,
                                                               .Message = std::move( InMessage ) } );
}

} // namespace

/**
 * Public
 */

Lumen::Script::TScriptResult<Lumen::Script::FValue>
Lumen::Runtime::MakeConsoleArgumentDocument ( const TSpan<const FString> InTokens,
                                              const TSpan<const FStringView> InFields ) noexcept
{
    TVector<FString> Named;
    TVector<FStringView> Positionals;
    FString UnknownName;
    Algo::ForEach( InTokens, [&] ( const FString &InToken )
    {
        const FStringView Token = InToken;
        if ( not IsNamedArgument( Token ) )
        {
            Positionals.push_back( Token );
            return;
        }

        const USize KeyEnd     = Token.find_first_of( ".=" );
        const FStringView Head = Token.substr( 0ULL, KeyEnd );
        const auto Field       = Algo::FindIfOrNone( InFields, [Head] ( const FStringView InField ) noexcept -> Bool
        {
            return EqualsIgnoreCase( InField, Head );
        } );
        if ( not Field )
        {
            UnknownName = FString( Token.substr( 0ULL, Token.find( '=' ) ) );
            return;
        }

        /**
         * NOTE: Rewritten with the field's spelling, so that casings of one name collapse.
         */
        FString Canonical( *Field );
        Canonical += Token.substr( KeyEnd );
        Named.push_back( std::move( Canonical ) );
    } );
    if ( not UnknownName.empty() )
    {
        return RefuseArguments( std::format( "unknown argument '{}'", UnknownName ) );
    }

    const TVector<FStringView> Assignments( Named.begin(), Named.end() );
    Parser::TParseResult<Script::FValue> Document = Parser::ReadAssignments( Assignments );
    if ( not Document )
    {
        return RefuseArguments( Document.Error().ToString() );
    }

    USize Position = 0ULL;
    Algo::ForEach( InFields, [&] ( const FStringView InField )
    {
        if ( Position < Positionals.size() and not Document->HasKey( InField ) )
        {
            Document->Append( FString( InField ), Script::FValue::MakeString( FString( Positionals[Position] ) ) );
            ++Position;
        }
    } );
    if ( Position < Positionals.size() )
    {
        return RefuseArguments( std::format( "too many arguments, from '{}'", Positionals[Position] ) );
    }
    return std::move( *Document );
}

/* */

Lumen::Script::FScriptError Lumen::Runtime::MakeConsoleValueRefusal ( FString InMessage,
                                                                      const TSpan<const FString> InAccepted ) noexcept
{
    InMessage += " (expected one of: ";
    Algo::ForEach( InAccepted, [&InMessage, bFirst = true] ( const FString &InValue ) mutable
    {
        InMessage += bFirst ? "" : ", ";
        InMessage += InValue;
        bFirst = false;
    } );
    InMessage += ')';
    return Script::FScriptError{ .Code = Script::EScriptErrorCode::TypeMismatch, .Message = std::move( InMessage ) };
}

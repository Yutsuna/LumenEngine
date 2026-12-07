/**
 * @file TextScanner.inl
 * @brief Inline implementations of generic text scanning utilities.
 */

#pragma once

#include <String/StringUtils.hpp>
#include <String/TextScanner.hpp>

/**
 * Public
 */

/* */

constexpr Lumen::FTextScanner::FTextScanner ( const FStringView InText, const USize InStartLine ) noexcept
    : Text( InText ), CurLine( InStartLine )
{
    /* */
}

/* */

constexpr Lumen::AnsiChar Lumen::FTextScanner::Take () noexcept
{
    if ( AtEnd() )
    {
        return '\0';
    }
    const AnsiChar Character = Text.at( Pos++ );
    if ( Character == '\n' )
    {
        ++CurLine;
        CurColumn = 1U;
    }
    else
    {
        ++CurColumn;
    }
    return Character;
}

/* */

constexpr Lumen::Bool Lumen::FTextScanner::Eat ( const AnsiChar InCharacter ) noexcept
{
    if ( AtEnd() or Peek() != InCharacter )
    {
        return false;
    }
    Take();
    return true;
}

/* */

constexpr Lumen::Bool Lumen::FTextScanner::Eat ( const FStringView InWord ) noexcept
{
    if ( not Rest().starts_with( InWord ) )
    {
        return false;
    }
    for ( USize Index = 0U; Index < InWord.size(); ++Index )
    {
        Take();
    }
    return true;
}

/* */

constexpr void Lumen::FTextScanner::SkipSpaces () noexcept
{
    while ( IsSpace( Peek() ) )
    {
        Take();
    }
}

/* */

constexpr void Lumen::FTextScanner::SkipInlineSpaces () noexcept
{
    while ( IsBlank( Peek() ) )
    {
        Take();
    }
}

/* */

constexpr Lumen::FTextLine Lumen::FTextScanner::ReadLine () noexcept
{
    const USize Begin = Pos;
    const USize Line  = CurLine;
    while ( not AtEnd() and Peek() != '\n' )
    {
        Take();
    }
    const FStringView Contents = Text.substr( Begin, Pos - Begin );
    Eat( '\n' );
    return FTextLine{ .Text = Contents, .Line = static_cast<UInt32>( Line ), .Offset = Begin };
}

/* */

constexpr Lumen::Bool Lumen::FTextScanner::AtEnd () const noexcept
{
    return Pos >= Text.size();
}

/* */

constexpr Lumen::AnsiChar Lumen::FTextScanner::Peek ( const USize InAhead ) const noexcept
{
    return Pos + InAhead < Text.size() ? Text.at( Pos + InAhead ) : '\0';
}

/* */

constexpr Lumen::FStringView Lumen::FTextScanner::Rest () const noexcept
{
    return Text.substr( Pos );
}

/* */

constexpr Lumen::FStringView Lumen::FTextScanner::Since ( const USize InStart ) const noexcept
{
    return Text.substr( InStart, Pos - InStart );
}

/* */

constexpr Lumen::USize Lumen::FTextScanner::GetPos () const noexcept
{
    return Pos;
}

/* */

constexpr Lumen::USize Lumen::FTextScanner::GetLine () const noexcept
{
    return CurLine;
}

/* */

constexpr Lumen::USize Lumen::FTextScanner::GetColumn () const noexcept
{
    return CurColumn;
}

/* */

constexpr Lumen::FStringView Lumen::ReadIdentifier ( const FStringView InSource, USize &InOutOffset ) noexcept
{
    InOutOffset = SkipWhitespace( InSource, InOutOffset );
    if ( InOutOffset >= InSource.size() or not IsAsciiIdentifierChar( InSource.at( InOutOffset ) ) )
    {
        return {};
    }
    const USize Begin = InOutOffset++;
    while ( InOutOffset < InSource.size() and
            ( IsAsciiIdentifierChar( InSource.at( InOutOffset ) ) or IsDecimalDigit( InSource.at( InOutOffset ) ) ) )
    {
        ++InOutOffset;
    }
    return InSource.substr( Begin, InOutOffset - Begin );
}

/* */

template <typename TValue>
    requires Lumen::Concepts::CIsUnsignedIntegral<TValue>
constexpr Lumen::TOptional<TValue> Lumen::ReadUnsigned ( const FStringView InSource, USize &InOutOffset ) noexcept
{
    InOutOffset       = SkipWhitespace( InSource, InOutOffset );
    const USize Begin = InOutOffset;
    while ( InOutOffset < InSource.size() and IsDecimalDigit( InSource.at( InOutOffset ) ) )
    {
        ++InOutOffset;
    }
    TValue Value = 0;
    if ( Begin == InOutOffset or not TryParseNumber( InSource.substr( Begin, InOutOffset - Begin ), Value ) )
    {
        return {};
    }
    return TOptional<TValue>( Value );
}

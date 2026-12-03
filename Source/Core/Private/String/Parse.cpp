/**
 * @file Parse.cpp
 * @brief Implementations of the safe numeric parsing helpers.
 */

#include <String/Parse.hpp>
#include <String/StringUtils.hpp>

/**
 * Public
 */

Lumen::Bool Lumen::ReadNumber ( const FStringView InText, USize &InOutOffset, UInt32 &OutValue ) noexcept
{
    USize Offset = SkipWhitespace( InText, InOutOffset );
    if ( Offset >= InText.size() or not IsDecimalDigit( InText[Offset] ) ) [[unlikely]]
    {
        return false;
    }

    UInt32 Value = 0U;
    for ( ; Offset < InText.size() and IsDecimalDigit( InText[Offset] ); ++Offset )
    {
        const UInt32 Digit = static_cast<UInt32>( InText[Offset] - '0' );
        if ( Value > ( static_cast<UInt32>( -1 ) - Digit ) / 10U ) [[unlikely]]
        {
            return false;
        }
        Value = ( Value * 10U ) + Digit;
    }

    InOutOffset = Offset;
    OutValue    = Value;
    return true;
}

Lumen::TOptional<Lumen::UInt32> Lumen::ParseNumber ( const FStringView InText ) noexcept
{
    USize Offset = 0U;
    UInt32 Value = 0U;

    if ( not ReadNumber( InText, Offset, Value ) or Offset != InText.size() ) [[unlikely]]
    {
        return {};
    }
    return TOptional<UInt32>( Value );
}

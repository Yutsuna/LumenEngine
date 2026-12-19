/**
 * @file StringUtils.cpp
 * @brief Implementations of the allocating string helpers.
 */

#include <String/StringUtils.hpp>

#include <cmath>
#include <format>

/**
 * Private
 */

namespace
{

/**
 * @struct FUTF8Lead
 * @brief Properties of a multi-byte UTF-8 sequence announced by its lead byte.
 */
struct FUTF8Lead final
{
    Lumen::USize Length;          /**< Total byte count of the sequence. */
    Lumen::UInt32 Payload;        /**< Code point bits carried by the lead byte. */
    Lumen::UInt32 FirstCodePoint; /**< Smallest code point that needs this length; anything below is overlong. */
};

/* */

/** @brief Classifies a multi-byte lead; empty for continuation bytes and for leads of no valid length. */
inline Lumen::TOptional<FUTF8Lead> ClassifyUTF8Lead ( const Lumen::UInt32 InLead ) noexcept
{
    if ( ( InLead & 0xE0U ) == 0xC0U )
    {
        return Lumen::TOptional<FUTF8Lead>( FUTF8Lead{ 2U, InLead & 0x1FU, 0x80U } );
    }
    if ( ( InLead & 0xF0U ) == 0xE0U )
    {
        return Lumen::TOptional<FUTF8Lead>( FUTF8Lead{ 3U, InLead & 0x0FU, 0x800U } );
    }
    if ( ( InLead & 0xF8U ) == 0xF0U )
    {
        return Lumen::TOptional<FUTF8Lead>( FUTF8Lead{ 4U, InLead & 0x07U, 0x10000U } );
    }
    return {};
}

/* */

/** @brief Checks if the value is a Unicode scalar value: in range and not a UTF-16 surrogate. */
inline Lumen::Bool IsUnicodeScalar ( const Lumen::UInt32 InCodePoint ) noexcept
{
    return InCodePoint <= 0x10FFFFU and not Lumen::IsHighSurrogate( InCodePoint ) and not Lumen::IsLowSurrogate( InCodePoint );
}

} // namespace

/**
 * Public
 */

Lumen::Bool
Lumen::AppendUInt64 ( AnsiChar *const InOutBuffer, USize &InOutOffset, const USize InCapacity, const UInt64 InValue ) noexcept
{
    if ( InOutBuffer == nullptr or InCapacity == 0 or InOutOffset >= InCapacity - 1 )
    {
        return false;
    }

    const auto Converted = std::to_chars( InOutBuffer + InOutOffset, InOutBuffer + InCapacity - 1, InValue );
    if ( Converted.ec != std::errc{} )
    {
        return false;
    }

    InOutOffset              = static_cast<USize>( Converted.ptr - InOutBuffer );
    InOutBuffer[InOutOffset] = '\0';
    return true;
}

Lumen::FString Lumen::ToString ( const UInt64 InValue ) noexcept
{
    FString Result( 32U, '\0' );
    USize Offset = 0U;
    static_cast<void>( AppendUInt64( Result.data(), Offset, Result.size(), InValue ) );
    Result.resize( Offset );
    return Result;
}

Lumen::FString Lumen::ToString ( const Int64 InValue ) noexcept
{
    if ( InValue >= 0 )
    {
        return ToString( static_cast<UInt64>( InValue ) );
    }
    const UInt64 Magnitude = static_cast<UInt64>( -( InValue + 1 ) ) + 1ULL;
    FString Result         = ToString( Magnitude );
    Result.insert( Result.begin(), '-' );
    return Result;
}

/* */

Lumen::FString Lumen::ReplaceAll ( const FStringView InText, const FStringView InPattern, const FStringView InReplacement )
{
    if ( InPattern.empty() )
    {
        return FString( InText );
    }

    FString Result;
    USize Offset = 0U;
    for ( USize Found = InText.find( InPattern ); Found != FStringView::npos; Found = InText.find( InPattern, Offset ) )
    {
        Result.append( InText.substr( Offset, Found - Offset ) );
        Result.append( InReplacement );
        Offset = Found + InPattern.size();
    }
    Result.append( InText.substr( Offset ) );
    return Result;
}

/* */

Lumen::Bool Lumen::MatchesWildcard ( const FStringView InPattern, const FStringView InText ) noexcept
{
    constexpr USize NoStar = static_cast<USize>( -1 );

    USize PatternIndex = 0U;
    USize TextIndex    = 0U;
    USize StarPattern  = NoStar;
    USize StarText     = 0U;

    while ( TextIndex < InText.size() )
    {
        if ( PatternIndex < InPattern.size() and
             ( InPattern[PatternIndex] == '?' or InPattern[PatternIndex] == InText[TextIndex] ) )
        {
            ++PatternIndex;
            ++TextIndex;
        }
        else if ( PatternIndex < InPattern.size() and InPattern[PatternIndex] == '*' )
        {
            StarPattern = PatternIndex++;
            StarText    = TextIndex;
        }
        else if ( StarPattern != NoStar )
        {
            PatternIndex = StarPattern + 1U;
            TextIndex    = ++StarText;
        }
        else
        {
            return false;
        }
    }

    while ( PatternIndex < InPattern.size() and InPattern[PatternIndex] == '*' )
    {
        ++PatternIndex;
    }
    return PatternIndex == InPattern.size();
}

/* */

Lumen::TOptional<Lumen::UInt32> Lumen::DecodeUTF8 ( const FStringView InText, USize &InOutOffset ) noexcept
{
    if ( InOutOffset >= InText.size() )
    {
        return {};
    }

    const FStringView Sequence = InText.substr( InOutOffset );
    const UInt32 LeadByte      = static_cast<UInt8>( Sequence.front() );

    /** NOTE: Consumed up front, so every rejection below advances by exactly one byte. */
    ++InOutOffset;

    if ( LeadByte <= 0x7FU ) [[likely]]
    {
        return TOptional<UInt32>( LeadByte );
    }

    LUMEN_OPTIONAL( Lead, ClassifyUTF8Lead( LeadByte ) );
    if ( Sequence.size() < Lead.Length )
    {
        return {};
    }

    UInt32 CodePoint = Lead.Payload;
    for ( const AnsiChar Character : Sequence.substr( 1U, Lead.Length - 1U ) )
    {
        const UInt32 Continuation = static_cast<UInt8>( Character );
        if ( ( Continuation & 0xC0U ) != 0x80U )
        {
            return {};
        }
        CodePoint = ( CodePoint << 6U ) | ( Continuation & 0x3FU );
    }

    if ( CodePoint < Lead.FirstCodePoint or not IsUnicodeScalar( CodePoint ) )
    {
        return {};
    }

    InOutOffset += Lead.Length - 1U;
    return TOptional<UInt32>( CodePoint );
}

/* */

Lumen::TOptional<Lumen::UInt32> Lumen::DecodeUTF16 ( const UInt16 InCodeUnit, UInt16 &InOutHighSurrogate ) noexcept
{
    const UInt32 HighSurrogate = InOutHighSurrogate;
    InOutHighSurrogate         = 0U;

    if ( IsHighSurrogate( InCodeUnit ) )
    {
        InOutHighSurrogate = InCodeUnit;
        return {};
    }
    if ( not IsLowSurrogate( InCodeUnit ) ) [[likely]]
    {
        return TOptional<UInt32>( static_cast<UInt32>( InCodeUnit ) );
    }
    if ( HighSurrogate == 0U )
    {
        return {};
    }
    return TOptional<UInt32>( CombineSurrogates( HighSurrogate, InCodeUnit ) );
}

/* */

void Lumen::AppendJsonQuotedString ( FString &Out, const FStringView InText )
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

void Lumen::AppendFloatKindPreserving ( FString &Out,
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

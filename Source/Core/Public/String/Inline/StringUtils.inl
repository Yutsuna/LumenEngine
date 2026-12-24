/**
 * @file StringUtils.inl
 * @brief Inline implementations of StringUtils functions.
 */

#pragma once

#include <Algo/Any.hpp>
#include <String/StringUtils.hpp>

/**
 * Public
 */

constexpr Lumen::Bool Lumen::IsSpace ( const AnsiChar InChar ) noexcept
{
    return InChar == ' ' or static_cast<UInt32>( InChar - '\t' ) < 5U;
}

/* */

constexpr Lumen::Bool Lumen::IsSpace ( const AnsiChar *const InCString ) noexcept
{
    if ( InCString == nullptr ) [[unlikely]]
    {
        return false;
    }

    return not Algo::AnyOf( FStringView( InCString ), [] ( AnsiChar Char ) noexcept
    {
        return not IsSpace( Char );
    } );
}

/* */

constexpr Lumen::FStringView Lumen::StripBOM ( Lumen::FStringView InString ) noexcept
{
    if ( InString.starts_with( "\xEF\xBB\xBF" ) )
    {
        InString.remove_prefix( 3 );
    }
    return InString;
}

/* */

constexpr Lumen::Bool Lumen::IsBlank ( const AnsiChar InChar ) noexcept
{
    return InChar == ' ' or InChar == '\t';
}

/* */

constexpr Lumen::Bool Lumen::IsDecimalDigit ( const AnsiChar InChar ) noexcept
{
    return InChar >= '0' and InChar <= '9';
}

/* */

constexpr Lumen::Bool Lumen::IsSpace ( FStringView InStringView ) noexcept
{
    return not Algo::AnyOf( InStringView, [] ( AnsiChar Char ) noexcept
    {
        return not IsSpace( Char );
    } );
}

/* */

constexpr Lumen::AnsiChar Lumen::ToLower ( const AnsiChar InChar ) noexcept
{
    const auto U = static_cast<UInt8>( InChar );
    return ( static_cast<UInt8>( U - 'A' ) < 26U ) ? static_cast<AnsiChar>( U | 0x20 ) : InChar; /** NOLINT */
}

/* */

constexpr Lumen::Bool Lumen::IsAlpha ( const AnsiChar InChar ) noexcept
{
    return ( InChar >= 'a' and InChar <= 'z' ) or ( InChar >= 'A' and InChar <= 'Z' );
}

/* */

constexpr Lumen::Bool Lumen::IsAlphaNumeric ( const AnsiChar InChar ) noexcept
{
    return IsAlpha( InChar ) or IsDecimalDigit( InChar );
}

/* */

constexpr Lumen::Bool Lumen::IsAsciiIdentifierChar ( const AnsiChar InCharacter ) noexcept
{
    return ( InCharacter >= 'a' and InCharacter <= 'z' ) or ( InCharacter >= 'A' and InCharacter <= 'Z' ) or
           ( InCharacter == '_' );
}

/* */

constexpr Lumen::Bool Lumen::IsPlainName ( const FStringView InName ) noexcept
{
    for ( const AnsiChar Character : InName )
    {
        if ( not IsAlphaNumeric( Character ) and Character != '_' and Character != '-' )
        {
            return false;
        }
    }
    return not InName.empty() and InName.front() != '-';
}

/* */

constexpr Lumen::USize Lumen::SkipWhitespace ( const FStringView InSource, USize InOffset ) noexcept
{
    while ( InOffset < InSource.size() and IsSpace( InSource[InOffset] ) ) /** NOLINT */
    {
        ++InOffset;
    }
    return InOffset;
}

/* */

constexpr Lumen::USize Lumen::SkipWhitespace ( FStringView InString ) noexcept
{
    return SkipWhitespace( InString, 0 );
}

/* */

constexpr Lumen::FStringView Lumen::TrimBlanks ( FStringView InString ) noexcept
{
    while ( not InString.empty() and IsBlank( InString.front() ) )
    {
        InString.remove_prefix( 1 );
    }
    while ( not InString.empty() and IsBlank( InString.back() ) )
    {
        InString.remove_suffix( 1 );
    }
    return InString;
}

/* */

constexpr Lumen::FString Lumen::ToLower ( FStringView InString )
{
    FString Result;
    Result.resize( InString.length() );

    FString::iterator WriteIt = Result.begin();
    Algo::ForEach( InString, [&WriteIt] ( const AnsiChar Char ) noexcept
    {
        *WriteIt = ToLower( Char );
        ++WriteIt;
    } );

    return Result;
}

constexpr void Lumen::ToLowerInline ( FString &InOutString ) noexcept
{
    Algo::ForEach( InOutString, [] ( AnsiChar &Char ) noexcept
    {
        Char = ToLower( Char );
    } );
}

/* */

constexpr Lumen::Bool Lumen::EqualsIgnoreCase ( FStringView InStringA, FStringView InStringB ) noexcept
{
    if ( InStringA.length() != InStringB.length() )
    {
        return false;
    }

    return Algo::Equal( InStringA, InStringB, [] ( const AnsiChar A, const AnsiChar B ) noexcept -> Bool
    {
        return ToLower( A ) == ToLower( B );
    } );
}

/* */

constexpr Lumen::Bool Lumen::StartsWithIgnoreCase ( const FStringView InText, const FStringView InPrefix ) noexcept
{
    return EqualsIgnoreCase( InText.substr( 0ULL, InPrefix.size() ), InPrefix );
}

/* */

template <typename TValue> Lumen::Bool Lumen::TryParseNumber ( const FStringView InToken, TValue &OutValue ) noexcept
{
    const auto Result = std::from_chars( InToken.data(), InToken.data() + InToken.size(), OutValue );
    return Result.ec == std::errc{} and Result.ptr == InToken.data() + InToken.size();
}

template <typename TValue>
Lumen::Bool Lumen::TryParseNumber ( const FStringView InToken, TValue &OutValue, const Int32 InBase ) noexcept
{
    const auto Result = std::from_chars( InToken.data(), InToken.data() + InToken.size(), OutValue, InBase );
    return Result.ec == std::errc{} and Result.ptr == InToken.data() + InToken.size();
}

/* */

constexpr Lumen::FStringView Lumen::StripParam ( FStringView InArgument ) noexcept
{
    while ( not InArgument.empty() and InArgument.front() == ' ' )
    {
        InArgument.remove_prefix( 1 );
    }
    return InArgument;
}

/* */

constexpr Lumen::FStringView Lumen::StripDashes ( FStringView InArgument ) noexcept
{
    if ( InArgument.starts_with( "--" ) )
    {
        InArgument.remove_prefix( 2 );
        return InArgument;
    }

    if ( InArgument.starts_with( '-' ) )
    {
        InArgument.remove_prefix( 1 );
        return InArgument;
    }

    return {};
}

/* */

constexpr Lumen::FStringView Lumen::AsOption ( const AnsiChar *const InRawCString ) noexcept
{
    if ( InRawCString == nullptr or InRawCString[0] != '-' )
    {
        return {};
    }
    return StripDashes( FStringView( InRawCString ) );
}

/* */

constexpr Lumen::Bool Lumen::AppendCString ( AnsiChar *const InOutBuffer,
                                             USize &InOutOffset,
                                             const USize InCapacity,
                                             const AnsiChar *const InCString ) noexcept
{
    if ( InOutBuffer == nullptr or InCString == nullptr or InCapacity == 0 ) [[unlikely]]
    {
        return false;
    }

    for ( const AnsiChar *Ptr = InCString; *Ptr != '\0'; ++Ptr )
    {
        if ( InOutOffset + 1 >= InCapacity )
        {
            return false;
        }
        InOutBuffer[InOutOffset++] = *Ptr;
    }

    InOutBuffer[InOutOffset] = '\0';
    return true;
}

/* */

inline void Lumen::AppendUTF8 ( FString &InOut, const UInt32 InCodePoint )
{
    static constexpr UInt32 Mask2Bytes   = 0xC0U;
    static constexpr UInt32 Mask3Bytes   = 0xE0U;
    static constexpr UInt32 Mask4Bytes   = 0xF0U;
    static constexpr UInt32 Continuation = 0x80U;
    static constexpr UInt32 Mask6Bits    = 0x3FU;

    if ( InCodePoint <= 0x7FU )
    {
        InOut.push_back( static_cast<AnsiChar>( InCodePoint ) );
    }
    else if ( InCodePoint <= 0x7FFU )
    {
        InOut.push_back( static_cast<AnsiChar>( Mask2Bytes | ( InCodePoint >> 6U ) ) );
        InOut.push_back( static_cast<AnsiChar>( Continuation | ( InCodePoint & Mask6Bits ) ) );
    }
    else if ( InCodePoint <= 0xFFFFU )
    {
        InOut.push_back( static_cast<AnsiChar>( Mask3Bytes | ( InCodePoint >> 12U ) ) );
        InOut.push_back( static_cast<AnsiChar>( Continuation | ( ( InCodePoint >> 6U ) & Mask6Bits ) ) );
        InOut.push_back( static_cast<AnsiChar>( Continuation | ( InCodePoint & Mask6Bits ) ) );
    }
    else
    {
        InOut.push_back( static_cast<AnsiChar>( Mask4Bytes | ( InCodePoint >> 18U ) ) );
        InOut.push_back( static_cast<AnsiChar>( Continuation | ( ( InCodePoint >> 12U ) & Mask6Bits ) ) );
        InOut.push_back( static_cast<AnsiChar>( Continuation | ( ( InCodePoint >> 6U ) & Mask6Bits ) ) );
        InOut.push_back( static_cast<AnsiChar>( Continuation | ( InCodePoint & Mask6Bits ) ) );
    }
}

/* */

inline void Lumen::AppendBool ( FString &InOut, const Bool bInValue )
{
    InOut.append( bInValue ? "true" : "false" );
}

/* */

inline void Lumen::AppendSignedInteger ( FString &InOut, const UInt64 InMagnitude, const Bool bInNegative )
{
    if ( bInNegative and InMagnitude != 0 )
    {
        InOut.push_back( '-' );
    }
    InOut += ToString( InMagnitude );
}

/* */

inline void Lumen::AppendSeparated ( FString &InOutList, const FStringView InItem, const FStringView InSeparator )
{
    if ( not InOutList.empty() )
    {
        InOutList += InSeparator;
    }
    InOutList += InItem;
}

/* */

template <typename TRange, typename TProjection>
Lumen::FString Lumen::JoinStrings ( const TRange &InItems, const FStringView InSeparator, TProjection &&InProjection )
{
    FString Joined;
    Bool bFirst = true;
    Algo::ForEach( InItems, [&] ( const auto &InItem )
    {
        Joined += bFirst ? FStringView{} : InSeparator;
        Joined += Invoke( InProjection, InItem );
        bFirst = false;
    } );
    return Joined;
}

/* */

template <typename TRange> Lumen::FString Lumen::JoinStrings ( const TRange &InItems, const FStringView InSeparator )
{
    return JoinStrings( InItems, InSeparator, [] ( const auto &InItem ) noexcept -> FStringView
    {
        return FStringView( InItem );
    } );
}

/* */

inline void Lumen::AppendLine ( FString &InOut, const FStringView InLine )
{
    AppendSeparated( InOut, InLine, "\n" );
}

/* */

constexpr Lumen::Bool Lumen::IsHighSurrogate ( const UInt32 InCodeUnit ) noexcept
{
    return InCodeUnit >= 0xD800U and InCodeUnit <= 0xDBFFU;
}

/* */

constexpr Lumen::Bool Lumen::IsLowSurrogate ( const UInt32 InCodeUnit ) noexcept
{
    return InCodeUnit >= 0xDC00U and InCodeUnit <= 0xDFFFU;
}

/* */

constexpr Lumen::UInt32 Lumen::CombineSurrogates ( const UInt32 InHighSurrogate, const UInt32 InLowSurrogate ) noexcept
{
    return 0x10000U + ( ( InHighSurrogate - 0xD800U ) << 10U ) + ( InLowSurrogate - 0xDC00U );
}

/* */

constexpr Lumen::Bool Lumen::IsControlCodePoint ( const UInt32 InCodePoint ) noexcept
{
    return InCodePoint < 0x20U or ( InCodePoint >= 0x7FU and InCodePoint <= 0x9FU );
}

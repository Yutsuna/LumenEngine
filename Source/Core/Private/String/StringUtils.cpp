/**
 * @file StringUtils.cpp
 * @brief Implementations of the allocating string helpers.
 */

#include <String/StringUtils.hpp>

#include <cmath>
#include <format>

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

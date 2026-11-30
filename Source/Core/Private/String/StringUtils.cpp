/**
 * @file StringUtils.cpp
 * @brief Implementations of the allocating string helpers.
 */

#include <String/StringUtils.hpp>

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

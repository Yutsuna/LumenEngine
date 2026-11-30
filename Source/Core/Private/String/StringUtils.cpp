/**
 * @file StringUtils.cpp
 * @brief Implementations of the allocating string helpers.
 */

#include <String/StringUtils.hpp>

namespace Lumen
{

FString ToString ( const UInt64 InValue ) noexcept
{
    FString Result( 32U, '\0' );
    USize Offset = 0U;
    static_cast<void>( AppendUInt64( Result.data(), Offset, Result.size(), InValue ) );
    Result.resize( Offset );
    return Result;
}

FString ToString ( const Int64 InValue ) noexcept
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

} // namespace Lumen

/**
 * @file Hash.cpp
 * @brief Content hashing implementations.
 */

#include <Algo/ForEach.hpp>
#include <Templates/Hash.hpp>

Lumen::UInt64 Lumen::FHash::BytesHash ( const TSpan<const Byte> InBytes ) noexcept
{
    UInt64 Hash = 0XCBF29CE484222325ULL;
    Algo::ForEach( InBytes, [&Hash] ( const Byte InByte ) noexcept
    {
        Hash ^= static_cast<UInt64>( InByte );
        Hash *= 0X100000001B3ULL;
    } );
    return Hash;
}

Lumen::UInt64 Lumen::FHash::StringHash ( const FStringView InString ) noexcept
{
    const TSpan<const Byte> Bytes( reinterpret_cast<const Byte *>( InString.data() ), InString.size() );
    return HashCombine( BytesHash( Bytes ), static_cast<UInt64>( InString.size() ) );
}

Lumen::UInt64 Lumen::FHash::HashCombine ( const UInt64 InSeed, const UInt64 InValue ) noexcept
{
    return InSeed ^ ( InValue + 0X9E3779B97F4A7C15ULL + ( InSeed << 6U ) + ( InSeed >> 2U ) );
}

/**
 * @file Hash.inl
 * @brief Inline hash functions implementations.
 */

#pragma once

#include <Algo/ForEach.hpp>
#include <Templates/Hash.hpp>

template <class TObjectType> consteval Lumen::UInt64 Lumen::FHash::TypeHash () noexcept
{

    /**
     * INFO: Use pretty function name as the basis for the hash.
     * because it is stable across TUs, modules, and runs for a given compiler.
     */
    constexpr FStringView PrettyName = __PRETTY_FUNCTION__;
    UInt64 ULHash                    = 0XCBF29CE484222325ULL;

    /**
     * INFO: FNV-1a hash over the pretty-printed type signature.
     */
    for ( const AnsiChar Char : PrettyName )
    {
        ULHash ^= static_cast<UInt64>( Char );
        ULHash *= 0X100000001B3ULL;
    }
    return ULHash;
}

constexpr Lumen::UInt64 Lumen::FHash::BytesHash ( const TSpan<const Byte> InBytes ) noexcept
{
    UInt64 Hash = 0XCBF29CE484222325ULL;
    Algo::ForEach( InBytes, [&Hash] ( const Byte InByte ) noexcept
    {
        Hash ^= static_cast<UInt64>( InByte );
        Hash *= 0X100000001B3ULL;
    } );
    return Hash;
}

constexpr Lumen::UInt64 Lumen::FHash::StringHash ( const FStringView InString ) noexcept
{
    const TSpan<const Byte> Bytes( reinterpret_cast<const Byte *>( InString.data() ), InString.size() );
    return HashCombine( BytesHash( Bytes ), static_cast<UInt64>( InString.size() ) );
}

constexpr Lumen::UInt64 Lumen::FHash::HashCombine ( const UInt64 InSeed, const UInt64 InValue ) noexcept
{
    return InSeed ^ ( InValue + 0X9E3779B97F4A7C15ULL + ( InSeed << 6U ) + ( InSeed >> 2U ) );
}

constexpr Lumen::UInt64 Lumen::FHash::Mix64 ( const UInt64 InValue ) noexcept
{
    UInt64 Hash = InValue;

    Hash ^= Hash >> 33U;
    Hash *= 0xFF51AFD7ED558CCDULL;
    Hash ^= Hash >> 33U;
    Hash *= 0xC4CEB9FE1A85EC53ULL;
    Hash ^= Hash >> 33U;
    return Hash;
}

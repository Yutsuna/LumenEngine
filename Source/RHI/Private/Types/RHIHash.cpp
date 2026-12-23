/**
 * @file RHIHash.cpp
 * @brief Implements stable content hashing.
 */

#include <RHI/Types/RHIHash.hpp>

#include <Templates/Hash.hpp>

/**
 * Public
 */

Lumen::UInt64 Lumen::RHI::RHIHashBytes ( const TSpan<const Byte> InBytes ) noexcept
{
    return FHash::BytesHash( InBytes );
}

/* */

Lumen::UInt64 Lumen::RHI::RHIHashCombine ( const UInt64 InSeed, const UInt64 InValue ) noexcept
{
    return FHash::HashCombine( InSeed, InValue );
}

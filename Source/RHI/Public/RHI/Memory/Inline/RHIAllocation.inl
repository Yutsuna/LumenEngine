/**
 * @file RHIAllocation.inl
 * @brief Inline implementation of FRHIAllocation.
 */

#pragma once

#include <RHI/Memory/RHIAllocation.hpp>

/**
 * Public
 */

constexpr Lumen::Bool Lumen::RHI::FRHIAllocation::IsValid () const noexcept
{
    return Id.IsValid() and Size > 0ULL;
}

/* */

inline Lumen::Bool Lumen::RHI::FRHIAllocation::Contains ( const UInt64 InOffset, const UInt64 InSize ) const noexcept
{
    return IsValid() and InOffset >= Offset and InSize <= Size and InOffset - Offset <= Size - InSize;
}

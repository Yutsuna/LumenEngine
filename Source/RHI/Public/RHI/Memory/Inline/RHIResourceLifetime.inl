/**
 * @file RHIResourceLifetime.inl
 * @brief Inline implementation of RHI resource lifetime overlap checks.
 */

#pragma once

#include <RHI/Memory/RHIResourceLifetime.hpp>

/**
 * Public
 */

constexpr Lumen::Bool Lumen::RHI::FRHIResourceLifetime::IsValid () const noexcept
{
    return End >= Begin;
}

/* */

inline Lumen::Bool Lumen::RHI::FRHIResourceLifetime::Overlaps ( const FRHIResourceLifetime &InOther ) const noexcept
{
    return IsValid() and InOther.IsValid() and Begin < InOther.End and InOther.Begin < End;
}

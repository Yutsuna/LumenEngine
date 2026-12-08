/**
 * @file RHIMemoryBudget.inl
 * @brief Inline implementation of FRHIMemoryBudget.
 */

#pragma once

#include <RHI/Memory/RHIMemoryBudget.hpp>

/**
 * Public
 */

constexpr Lumen::UInt64 Lumen::RHI::FRHIMemoryBudget::GetCapacity () const noexcept
{
    return Capacity;
}

/**
 * @file RHIMemoryClass.inl
 * @brief Inline implementation of the RHIMemoryClass functions.
 */

#pragma once

#include <RHI/Memory/RHIMemoryClass.hpp>

/**
 * Public
 */

constexpr Lumen::Bool Lumen::RHI::IsRHICpuAccessible ( const ERHIMemoryClass InClass ) noexcept
{
    return InClass == ERHIMemoryClass::Upload or InClass == ERHIMemoryClass::Readback;
}

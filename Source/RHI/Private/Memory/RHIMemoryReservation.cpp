/**
 * @file RHIMemoryReservation.cpp
 * @brief Implements the share of a memory budget that one live resource holds.
 */

#include <RHI/Memory/RHIMemoryReservation.hpp>

#include <utility>

/**
 * Public
 */

Lumen::RHI::FRHIMemoryReservation::FRHIMemoryReservation ( TSharedPtr<FRHIMemoryBudget> InBudget,
                                                           const ERHIMemoryClass InMemoryClass,
                                                           const UInt64 InSize ) noexcept
    : Budget( std::move( InBudget ) )
{
    if ( Budget and InMemoryClass == ERHIMemoryClass::DeviceLocal and Budget->TryReserve( InSize ) )
    {
        Size = InSize;
    }
}

/* */

Lumen::RHI::FRHIMemoryReservation::~FRHIMemoryReservation () noexcept
{
    if ( Size > 0ULL )
    {
        Budget->Release( Size );
    }
}

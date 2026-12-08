/**
 * @file RHIMemoryBudget.cpp
 * @brief Implements atomic memory budget accounting.
 */

#include <RHI/Memory/RHIMemoryBudget.hpp>

/**
 * Public
 */

Lumen::RHI::FRHIMemoryBudget::FRHIMemoryBudget ( const UInt64 InCapacity ) noexcept : Capacity( InCapacity ), Used( 0ULL )
{
    /* */
}

/* */

Lumen::Bool Lumen::RHI::FRHIMemoryBudget::TryReserve ( const UInt64 InSize ) noexcept
{
    UInt64 Current = Used.load( std::memory_order_relaxed );

    while ( true )
    {
        if ( InSize > Capacity or Current > Capacity - InSize )
        {
            return false;
        }
        if ( Used.compare_exchange_weak( Current, Current + InSize, std::memory_order_acq_rel ) )
        {
            return true;
        }
    }
}

/* */

void Lumen::RHI::FRHIMemoryBudget::Release ( const UInt64 InSize ) noexcept
{
    UInt64 Current = Used.load( std::memory_order_relaxed );

    while ( not Used.compare_exchange_weak( Current, InSize <= Current ? Current - InSize : 0ULL, std::memory_order_acq_rel ) )
    {
        /* */
    }
}

/* */

Lumen::UInt64 Lumen::RHI::FRHIMemoryBudget::GetUsed () const noexcept
{
    return Used.load( std::memory_order_acquire );
}

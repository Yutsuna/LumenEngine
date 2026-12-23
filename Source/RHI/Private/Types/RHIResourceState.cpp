/**
 * @file RHIResourceState.cpp
 * @brief Implements resource-state masks and transition checks.
 */

#include <RHI/Types/RHIResourceState.hpp>

/**
 * Public
 */

Lumen::Bool Lumen::RHI::IsValidRHIResourceState ( const ERHIResourceState InState ) noexcept
{
    constexpr UInt32 Mask = static_cast<UInt32>( ERHIResourceState::Count ) - 1U;
    return ( static_cast<UInt32>( InState ) & ~Mask ) == 0U;
}

/* */

Lumen::Bool Lumen::RHI::IsValidRHIResourceTransition ( const ERHIResourceState InBefore,
                                                       const ERHIResourceState InAfter ) noexcept
{
    if ( not IsValidRHIResourceState( InBefore ) or not IsValidRHIResourceState( InAfter ) )
    {
        return false;
    }

    /**
     * INFO: Two unordered accesses in a row are not ordered by the state alone: staying in it is a barrier between the
     *       writes of the first and the accesses of the second.
     */
    return InBefore != InAfter or InAfter == ERHIResourceState::UnorderedAccess;
}

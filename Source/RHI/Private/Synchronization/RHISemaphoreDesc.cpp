/**
 * @file RHISemaphoreDesc.cpp
 * @brief Implements semaphore descriptor validation.
 */

#include <RHI/Synchronization/RHISemaphoreDesc.hpp>

/**
 * Public
 */

Lumen::RHI::FRHIExpected Lumen::RHI::FRHISemaphoreDesc::Validate () const noexcept
{
    if ( Type > ERHISemaphoreType::Timeline or ( Type == ERHISemaphoreType::Binary and InitialValue > 1ULL ) )
    {
        return MakeUnexpected<FRHIError>( MakeRHIInvalidSynchronization( "Invalid semaphore type or initial value" ) );
    }
    return {};
}

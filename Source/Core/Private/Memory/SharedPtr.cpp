/**
 * @file SharedPtr.cpp
 * @brief Shared Memory Pointer
 */

#include <Memory/SharedPtr.hpp>

/**
 * Public
 */

void Lumen::Internal::ReleaseReferenceController ( Lumen::Internal::FReferenceController *InController ) noexcept
{
    if ( ( InController != nullptr ) and InController->SharedCount.fetch_sub( 1, std::memory_order_acq_rel ) == 1 )
    {
        InController->DestroyObject();
        InController->Deallocate();
    }
}

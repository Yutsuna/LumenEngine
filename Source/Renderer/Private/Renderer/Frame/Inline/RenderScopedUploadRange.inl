/**
 * @file RenderScopedUploadRange.hpp
 * @brief Frees a staged upload range on every exit path after allocation.
 */

#pragma once

#include <Renderer/Frame/RenderScopedUploadRange.hpp>

/**
 * Public
 */

inline Lumen::FScopedUploadRange::FScopedUploadRange ( const Lumen::TSharedRef<Lumen::RHI::IRHIUploadAllocator> &InAllocator,
                                                       Lumen::RHI::FRHIUploadAllocation InAllocation ) noexcept
    : Allocator( InAllocator ), Allocation( std::move( InAllocation ) )
{
    /** Empty */
}

/* */

inline Lumen::FScopedUploadRange::~FScopedUploadRange () noexcept
{
    Free();
}

/* */

inline void Lumen::FScopedUploadRange::Free () noexcept
{
    if ( bActive )
    {
        static_cast<void>( Allocator->Free( Allocation.Allocation ) );
        bActive = false;
    }
}

/* */

inline const Lumen::RHI::FRHIUploadAllocation &Lumen::FScopedUploadRange::GetAllocation () const noexcept
{
    return Allocation;
}

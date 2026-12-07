/**
 * @file RenderScopedUploadRange.hpp
 * @brief Frees a staged upload range on every exit path after allocation.
 */

#pragma once

#include <Memory/SharedPtr.hpp>

#include <RHI/Memory/IRHIUploadAllocator.hpp>

namespace Lumen
{

/**
 * @class FScopedUploadRange
 * @brief Frees a staged upload range on every exit path after allocation.
 */
class FScopedUploadRange final
{
public:

    FScopedUploadRange ( const Lumen::TSharedRef<Lumen::RHI::IRHIUploadAllocator> &InAllocator,
                         Lumen::RHI::FRHIUploadAllocation &InAllocation ) noexcept;

    FScopedUploadRange ( const FScopedUploadRange & )           = delete;
    FScopedUploadRange &operator=( const FScopedUploadRange & ) = delete;
    FScopedUploadRange ( FScopedUploadRange && )                = delete;
    FScopedUploadRange &operator=( FScopedUploadRange && )      = delete;

    ~FScopedUploadRange () noexcept;

public:

    /** @brief Releases the range once; later calls are no-ops. */
    void Free () noexcept;

private:

    Lumen::TSharedRef<Lumen::RHI::IRHIUploadAllocator> Allocator;
    Lumen::RHI::FRHIUploadAllocation Allocation;
    Lumen::Bool bActive = true;
};

} // namespace Lumen

#include "Inline/RenderScopedUploadRange.inl"

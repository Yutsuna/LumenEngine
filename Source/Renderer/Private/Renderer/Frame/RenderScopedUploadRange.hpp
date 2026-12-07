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

    /** @brief Takes ownership of the allocation; the caller must not use its moved-from copy. */
    FScopedUploadRange ( const Lumen::TSharedRef<Lumen::RHI::IRHIUploadAllocator> &InAllocator,
                         Lumen::RHI::FRHIUploadAllocation InAllocation ) noexcept;

public:

    FScopedUploadRange ( const FScopedUploadRange & )           = delete;
    FScopedUploadRange &operator=( const FScopedUploadRange & ) = delete;
    FScopedUploadRange ( FScopedUploadRange && )                = delete;
    FScopedUploadRange &operator=( FScopedUploadRange && )      = delete;

    ~FScopedUploadRange () noexcept;

public:

    /** @brief Releases the range once; later calls are no-ops. */
    void Free () noexcept;

    /** @return The owned allocation; valid until destruction, buffer front survives Free (). */
    [[nodiscard]] const Lumen::RHI::FRHIUploadAllocation &GetAllocation () const noexcept;

private:

    Lumen::TSharedRef<Lumen::RHI::IRHIUploadAllocator> Allocator;
    Lumen::RHI::FRHIUploadAllocation Allocation;
    Lumen::Bool bActive = true;
};

} // namespace Lumen

#include "Inline/RenderScopedUploadRange.inl"

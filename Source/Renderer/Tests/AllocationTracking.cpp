/**
 * @file AllocationTracking.cpp
 * @brief Single set of test-only global allocation overrides for RendererTests.
 */

#include <Core/CoreDefinitions.hpp>
#include <Core/CoreTypes.hpp>

#include <AllocationTracking.hpp>
#include <Maths/Macros.hpp>

#include <cstdlib>
#include <new>

#if defined( LUMEN_PLATFORM_WINDOWS )
    #include <malloc.h>
#endif

/**
 * Private
 */

namespace
{
/** @brief Releases a block with the heap API matching Lumen::TrackedAllocate. */
void FreeTrackedAllocation ( void *const InPointer,
                             LUMEN_MAYBE_UNUSED const Lumen::USize InAlignment = alignof( std::max_align_t ) ) noexcept
{
#if defined( LUMEN_PLATFORM_WINDOWS )
    /**
     * INFO: UCRT provides _aligned_malloc instead of std::aligned_alloc. Over-aligned blocks
     *       must be released with _aligned_free; default-aligned blocks come from malloc.
     */
    if ( InAlignment > alignof( std::max_align_t ) )
    {
        _aligned_free( InPointer );
        return;
    }
#endif
    std::free( InPointer );
}
} // namespace

/**
 * Public
 */

Lumen::TAtomic<Lumen::UInt64> Lumen::GTrackedAllocations{ 0ULL };
Lumen::TAtomic<Lumen::Bool> Lumen::bTrackingAllocations{ false };

[[nodiscard]] void *Lumen::TrackedAllocate ( const Lumen::USize InSize, const Lumen::USize InAlignment ) noexcept
{
    if ( bTrackingAllocations.load( std::memory_order_relaxed ) )
    {
        GTrackedAllocations.fetch_add( 1ULL, std::memory_order_relaxed );
    }

    if ( InAlignment <= alignof( std::max_align_t ) )
    {
        return std::malloc( InSize );
    }

#if defined( LUMEN_PLATFORM_WINDOWS )
    return _aligned_malloc( InSize, InAlignment );
#else
    const Lumen::USize AlignedSize = ( ( InSize + InAlignment - 1U ) / InAlignment ) * InAlignment;
    return std::aligned_alloc( InAlignment, AlignedSize );
#endif
}

/** INFO: Test-only global allocation hooks; engine code never replaces the global allocator. */
void *operator new( const Lumen::USize InSize )
{
    void *const Result = Lumen::TrackedAllocate( InSize, alignof( std::max_align_t ) );
    if ( Result == nullptr ) [[unlikely]]
    {
        std::abort();
    }
    return Result;
}

void *operator new[]( const Lumen::USize InSize )
{
    return ::operator new( InSize );
}

void *operator new( const Lumen::USize InSize, const std::align_val_t InAlignment )
{
    void *const Result = Lumen::TrackedAllocate( InSize, static_cast<Lumen::USize>( InAlignment ) );
    if ( Result == nullptr ) [[unlikely]]
    {
        std::abort();
    }
    return Result;
}

void *operator new[]( const Lumen::USize InSize, const std::align_val_t InAlignment )
{
    return ::operator new( InSize, InAlignment );
}

void *operator new( const Lumen::USize InSize, const std::nothrow_t & ) noexcept
{
    return Lumen::TrackedAllocate( InSize, alignof( std::max_align_t ) );
}

void *operator new[]( const Lumen::USize InSize, const std::nothrow_t & ) noexcept
{
    return Lumen::TrackedAllocate( InSize, alignof( std::max_align_t ) );
}

void *operator new( const Lumen::USize InSize, const std::align_val_t InAlignment, const std::nothrow_t & ) noexcept
{
    return Lumen::TrackedAllocate( InSize, static_cast<Lumen::USize>( InAlignment ) );
}

void *operator new[]( const Lumen::USize InSize, const std::align_val_t InAlignment, const std::nothrow_t & ) noexcept
{
    return Lumen::TrackedAllocate( InSize, static_cast<Lumen::USize>( InAlignment ) );
}

void operator delete( void *const InPointer ) noexcept
{
    FreeTrackedAllocation( InPointer );
}

void operator delete[]( void *const InPointer ) noexcept
{
    FreeTrackedAllocation( InPointer );
}

void operator delete( void *const InPointer, const Lumen::USize ) noexcept
{
    FreeTrackedAllocation( InPointer );
}

void operator delete[]( void *const InPointer, const Lumen::USize ) noexcept
{
    FreeTrackedAllocation( InPointer );
}

void operator delete( void *const InPointer, const std::align_val_t InAlignment ) noexcept
{
    FreeTrackedAllocation( InPointer, static_cast<Lumen::USize>( InAlignment ) );
}

void operator delete[]( void *const InPointer, const std::align_val_t InAlignment ) noexcept
{
    FreeTrackedAllocation( InPointer, static_cast<Lumen::USize>( InAlignment ) );
}

void operator delete( void *const InPointer, const Lumen::USize, const std::align_val_t InAlignment ) noexcept
{
    FreeTrackedAllocation( InPointer, static_cast<Lumen::USize>( InAlignment ) );
}

void operator delete[]( void *const InPointer, const Lumen::USize, const std::align_val_t InAlignment ) noexcept
{
    FreeTrackedAllocation( InPointer, static_cast<Lumen::USize>( InAlignment ) );
}

void operator delete( void *const InPointer, const std::nothrow_t & ) noexcept
{
    FreeTrackedAllocation( InPointer );
}

void operator delete[]( void *const InPointer, const std::nothrow_t & ) noexcept
{
    FreeTrackedAllocation( InPointer );
}

void operator delete( void *const InPointer, const std::align_val_t InAlignment, const std::nothrow_t & ) noexcept
{
    FreeTrackedAllocation( InPointer, static_cast<Lumen::USize>( InAlignment ) );
}

void operator delete[]( void *const InPointer, const std::align_val_t InAlignment, const std::nothrow_t & ) noexcept
{
    FreeTrackedAllocation( InPointer, static_cast<Lumen::USize>( InAlignment ) );
}

/**
 * @file RHIDescriptorBenchmarks.cpp
 * @brief CPU costs of the backend-neutral descriptor allocator over a fake pool backend; no native pool is created.
 */

#include <Benchmarks/Benchmark.hpp>
#include <Benchmarks/BenchmarkOptimizer.hpp>

#include <RHI/Bindings/IRHIDescriptorPoolBackend.hpp>
#include <RHI/Bindings/RHIDescriptorAllocatorBase.hpp>
#include <RHI/Bindings/RHIDescriptorAllocatorDesc.hpp>
#include <RHI/Types/RHIObjectBase.hpp>

#include <Templates/Hash.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace
{

    /** @brief Fake backend issuing monotonically increasing pool tokens without any native allocation. */
    class FFakeDescriptorPoolBackend final : public RHI::IRHIDescriptorPoolBackend
    {
    public:

        [[nodiscard]] TExpected<UInt64, RHI::FRHIError> CreatePool ( const UInt32 InCapacity ) noexcept override
        {
            Benchmarks::DoNotOptimize( InCapacity );
            return ++NextToken;
        }

        void ReleasePool ( const UInt64 InPool ) noexcept override
        {
            Benchmarks::DoNotOptimize( InPool );
        }

    private:

        UInt64 NextToken = 0ULL;
    };

    /** @brief Concrete descriptor allocator: the common base is abstract and needs an identity. */
    class FFakeDescriptorAllocator final : public RHI::FRHIDescriptorAllocatorBase
    {
    public:

        FFakeDescriptorAllocator ( const RHI::FRHIDescriptorAllocatorDesc &InDesc,
                                   RHI::IRHIDescriptorPoolBackend &InBackend ) noexcept
            : RHI::FRHIDescriptorAllocatorBase( InDesc, InBackend ),
              Identity( RHI::FRHIObjectId{ .Value = 1ULL }, FHash::TypeHash<FFakeDescriptorAllocator>() )
        {
            /* */
        }

        [[nodiscard]] RHI::FRHIObjectId GetId () const noexcept override
        {
            return Identity.GetId();
        }

        [[nodiscard]] FString GetDebugName () const noexcept override
        {
            return Identity.GetDebugName();
        }

        void SetDebugName ( const FStringView InName ) noexcept override
        {
            Identity.SetDebugName( InName );
        }

        [[nodiscard]] UInt64 GetBackendTypeTag () const noexcept override
        {
            return Identity.GetBackendTypeTag();
        }

    private:

        RHI::FRHIObjectBase Identity;
    };

    /** @brief Allocates Count single descriptors from one pre-grown pool. */
    LUMEN_BENCHMARK_ARGS( FRHIDescriptorAllocatorBase, FillActive, 100, 1000, 10000 )
    {
        const USize Count = static_cast<USize>( State.GetArgument() );
        FFakeDescriptorPoolBackend Backend;
        const RHI::FRHIDescriptorAllocatorDesc Desc{ .InitialCapacity = static_cast<UInt32>( Count ),
                                                     .MaximumCapacity = static_cast<UInt32>( Count ) };
        TVector<RHI::FRHIDescriptorAllocation> Allocations;
        Allocations.reserve( Count );

        State.SetItemsPerIteration( static_cast<UInt64>( Count ) );
        for ( auto _ : State )
        {
            FFakeDescriptorAllocator Allocator( Desc, Backend );
            Allocations.clear();
            for ( USize Index = 0U; Index < Count; ++Index )
            {
                auto Result = Allocator.Allocate( 1U );
                LUMEN_ASSERT( Result.HasValue() );
                Allocations.push_back( *Result );
            }
            Benchmarks::DoNotOptimize( Allocations.size() );
        }
    }

    /** @brief Allocates Count descriptors then frees them in allocation order (oldest first). */
    LUMEN_BENCHMARK_ARGS( FRHIDescriptorAllocatorBase, FillThenFreeInOrder, 100, 1000, 10000 )
    {
        const USize Count = static_cast<USize>( State.GetArgument() );
        FFakeDescriptorPoolBackend Backend;
        const RHI::FRHIDescriptorAllocatorDesc Desc{ .InitialCapacity = static_cast<UInt32>( Count ),
                                                     .MaximumCapacity = static_cast<UInt32>( Count ) };
        TVector<RHI::FRHIDescriptorAllocation> Allocations;
        Allocations.reserve( Count );

        State.SetItemsPerIteration( static_cast<UInt64>( Count ) );
        for ( auto _ : State )
        {
            FFakeDescriptorAllocator Allocator( Desc, Backend );
            Allocations.clear();
            for ( USize Index = 0U; Index < Count; ++Index )
            {
                auto Result = Allocator.Allocate( 1U );
                LUMEN_ASSERT( Result.HasValue() );
                Allocations.push_back( *Result );
            }
            for ( const RHI::FRHIDescriptorAllocation &Allocation : Allocations )
            {
                const RHI::FRHIExpected Freed = Allocator.Free( Allocation );
                Benchmarks::DoNotOptimize( Freed.HasValue() );
            }
        }
    }

    /** @brief Single-descriptor allocate/free churn. */
    LUMEN_BENCHMARK( FRHIDescriptorAllocatorBase, AllocateFreeChurn )
    {
        FFakeDescriptorPoolBackend Backend;
        const RHI::FRHIDescriptorAllocatorDesc Desc{ .InitialCapacity = 64U, .MaximumCapacity = 64U };
        FFakeDescriptorAllocator Allocator( Desc, Backend );

        State.SetItemsPerIteration( 1ULL );
        for ( auto _ : State )
        {
            auto Result = Allocator.Allocate( 1U );
            LUMEN_ASSERT( Result.HasValue() );
            const RHI::FRHIExpected Freed = Allocator.Free( *Result );
            Benchmarks::DoNotOptimize( Freed.HasValue() );
        }
    }

} // namespace

} // namespace Lumen

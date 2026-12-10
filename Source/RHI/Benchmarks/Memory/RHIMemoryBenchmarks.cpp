/**
 * @file RHIMemoryBenchmarks.cpp
 * @brief CPU costs of the portable RHI memory allocators, transient aliasing placement, defragmentation planning and
 * deferred-release polling; no device or GPU timing is involved.
 */

#include <Memory/RHIDefragmenter.hpp>
#include <Memory/RHITransientResourceAllocator.hpp>

#include <Benchmarks/Benchmark.hpp>
#include <Benchmarks/BenchmarkOptimizer.hpp>

#include <RHI/Memory/RHIDefragPlan.hpp>
#include <RHI/Memory/RHIRingAllocator.hpp>
#include <RHI/Memory/RHITlsfAllocator.hpp>
#include <RHI/Synchronization/RHIDeferredReleaseQueue.hpp>
#include <RHI/Types/RHITimeline.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace
{

    [[nodiscard]] RHI::FRHIAllocationDesc MakeAllocationDesc ( const UInt64 InSize ) noexcept
    {
        return RHI::FRHIAllocationDesc{ .Size = InSize, .Alignment = 16ULL, .MemoryClass = RHI::ERHIMemoryClass::DeviceLocal };
    }

    /** @brief Builds a batch whose lifetimes are either pairwise disjoint or all mutually overlapping. */
    [[nodiscard]] RHI::FRHITransientBatch MakeTransientBatch ( const USize InCount, const Bool bDisjointLifetimes ) noexcept
    {
        RHI::FRHITransientBatch Batch;
        Batch.Requests.reserve( InCount );
        for ( USize Index = 0U; Index < InCount; ++Index )
        {
            const RHI::FRHIResourceLifetime Lifetime =
                bDisjointLifetimes ? RHI::FRHIResourceLifetime{ .Begin = static_cast<UInt64>( Index ),
                                                                .End   = static_cast<UInt64>( Index + 1ULL ) }
                                   : RHI::FRHIResourceLifetime{ .Begin = 0ULL, .End = 1ULL };
            Batch.Requests.push_back( RHI::FRHITransientDesc{
                .Requirements = { .Size = 64ULL, .Alignment = 16ULL, .PreferredMemoryClass = {} }, .Lifetime = Lifetime } );
        }
        return Batch;
    }

    /** @brief Alias placement where every request may reuse all previous ranges (disjoint sequential lifetimes). */
    LUMEN_BENCHMARK_ARGS( FRHITransientResourceAllocator, AllocateDisjoint, 10, 100, 1000 )
    {
        const USize Count = static_cast<USize>( State.GetArgument() );
        RHI::FRHITransientResourceAllocator Allocator( RHI::FRHIObjectId{ .Value = 1ULL } );
        const RHI::FRHITransientBatch Batch = MakeTransientBatch( Count, true );

        State.SetItemsPerIteration( static_cast<UInt64>( Count ) );
        for ( auto _ : State )
        {
            Allocator.BeginBatch();
            auto Result = Allocator.Allocate( Batch );
            Allocator.EndBatch();
            LUMEN_ASSERT( Result.HasValue() );
            Benchmarks::DoNotOptimize( Result->size() );
        }
    }

    /** @brief Alias placement where no request may reuse any previous range (all lifetimes overlap). */
    LUMEN_BENCHMARK_ARGS( FRHITransientResourceAllocator, AllocateOverlapping, 100, 1000 )
    {
        const USize Count = static_cast<USize>( State.GetArgument() );
        RHI::FRHITransientResourceAllocator Allocator( RHI::FRHIObjectId{ .Value = 1ULL }, 64ULL * 1024ULL * 1024ULL );
        const RHI::FRHITransientBatch Batch = MakeTransientBatch( Count, false );

        State.SetItemsPerIteration( static_cast<UInt64>( Count ) );
        for ( auto _ : State )
        {
            Allocator.BeginBatch();
            auto Result = Allocator.Allocate( Batch );
            Allocator.EndBatch();
            Benchmarks::DoNotOptimize( Result.HasValue() );
            if ( Result )
            {
                Benchmarks::DoNotOptimize( Result->size() );
            }
        }
    }

    /** @brief Fills a fresh ring with Count live allocations; each Allocate scans the active set. */
    LUMEN_BENCHMARK_ARGS( FRHIRingAllocator, FillActive, 100, 1000, 10000 )
    {
        const USize Count                  = static_cast<USize>( State.GetArgument() );
        const UInt64 Capacity              = static_cast<UInt64>( Count ) * 64ULL;
        const RHI::FRHIAllocationDesc Desc = MakeAllocationDesc( 64ULL );
        TVector<RHI::FRHIAllocation> Allocations;
        Allocations.reserve( Count );

        State.SetItemsPerIteration( static_cast<UInt64>( Count ) );
        for ( auto _ : State )
        {
            RHI::FRHIRingAllocator Allocator( Capacity );
            Allocations.clear();
            for ( USize Index = 0U; Index < Count; ++Index )
            {
                auto Result = Allocator.Allocate( Desc );
                LUMEN_ASSERT( Result.HasValue() );
                Allocations.push_back( *Result );
            }
            Benchmarks::DoNotOptimize( Allocations.size() );
        }
    }

    /** @brief Single-allocation ring churn: mutex and active-set scan at size one. */
    LUMEN_BENCHMARK( FRHIRingAllocator, AllocateFreeChurn )
    {
        RHI::FRHIRingAllocator Allocator( 4096ULL );
        const RHI::FRHIAllocationDesc Desc = MakeAllocationDesc( 64ULL );

        State.SetItemsPerIteration( 1ULL );
        for ( auto _ : State )
        {
            auto Result = Allocator.Allocate( Desc );
            LUMEN_ASSERT( Result.HasValue() );
            const RHI::FRHIExpected Freed = Allocator.Free( *Result );
            Benchmarks::DoNotOptimize( Freed.HasValue() );
        }
    }

    /** @brief Fills a fresh TLSF arena with Count live allocations. */
    LUMEN_BENCHMARK_ARGS( FRHITlsfAllocator, FillActive, 100, 1000, 10000 )
    {
        const USize Count                  = static_cast<USize>( State.GetArgument() );
        const UInt64 Capacity              = static_cast<UInt64>( Count ) * 64ULL;
        const RHI::FRHIAllocationDesc Desc = MakeAllocationDesc( 64ULL );
        TVector<RHI::FRHIAllocation> Allocations;
        Allocations.reserve( Count );

        State.SetItemsPerIteration( static_cast<UInt64>( Count ) );
        for ( auto _ : State )
        {
            RHI::FRHITlsfAllocator Allocator( Capacity );
            Allocations.clear();
            for ( USize Index = 0U; Index < Count; ++Index )
            {
                auto Result = Allocator.Allocate( Desc );
                LUMEN_ASSERT( Result.HasValue() );
                Allocations.push_back( *Result );
            }
            Benchmarks::DoNotOptimize( Allocations.size() );
        }
    }

    /** @brief Fills then frees every allocation; each Free rebuilds and coalesces the whole free list. */
    LUMEN_BENCHMARK_ARGS( FRHITlsfAllocator, FillThenFreeAll, 100, 1000, 10000 )
    {
        const USize Count                  = static_cast<USize>( State.GetArgument() );
        const UInt64 Capacity              = static_cast<UInt64>( Count ) * 64ULL;
        const RHI::FRHIAllocationDesc Desc = MakeAllocationDesc( 64ULL );
        TVector<RHI::FRHIAllocation> Allocations;
        Allocations.reserve( Count );

        State.SetItemsPerIteration( static_cast<UInt64>( Count ) );
        for ( auto _ : State )
        {
            RHI::FRHITlsfAllocator Allocator( Capacity );
            Allocations.clear();
            for ( USize Index = 0U; Index < Count; ++Index )
            {
                auto Result = Allocator.Allocate( Desc );
                LUMEN_ASSERT( Result.HasValue() );
                Allocations.push_back( *Result );
            }
            for ( const RHI::FRHIAllocation &Allocation : Allocations )
            {
                const RHI::FRHIExpected Freed = Allocator.Free( Allocation );
                Benchmarks::DoNotOptimize( Freed.HasValue() );
            }
        }
    }

    /** @brief Single-allocation TLSF churn on an otherwise empty arena. */
    LUMEN_BENCHMARK( FRHITlsfAllocator, AllocateFreeChurn )
    {
        RHI::FRHITlsfAllocator Allocator( 4096ULL );
        const RHI::FRHIAllocationDesc Desc = MakeAllocationDesc( 64ULL );

        State.SetItemsPerIteration( 1ULL );
        for ( auto _ : State )
        {
            auto Result = Allocator.Allocate( Desc );
            LUMEN_ASSERT( Result.HasValue() );
            const RHI::FRHIExpected Freed = Allocator.Free( *Result );
            Benchmarks::DoNotOptimize( Freed.HasValue() );
        }
    }

    /** @brief Plans compaction of Count allocations spaced by unallocated holes. */
    LUMEN_BENCHMARK_ARGS( FRHIDefragmenter, BuildPlan, 100, 1000, 10000 )
    {
        const USize Count = static_cast<USize>( State.GetArgument() );
        RHI::FRHIDefragmenter Defragmenter( RHI::FRHIObjectId{ .Value = 1ULL } );
        TVector<RHI::FRHIAllocation> Allocations;
        Allocations.reserve( Count );
        for ( USize Index = 0U; Index < Count; ++Index )
        {
            Allocations.push_back(
                RHI::FRHIAllocation{ .Id          = RHI::FRHIAllocationId{ .Value = static_cast<UInt64>( Index + 1ULL ) },
                                     .Offset      = static_cast<UInt64>( Index ) * 128ULL,
                                     .Size        = 64ULL,
                                     .Alignment   = 16ULL,
                                     .MemoryClass = RHI::ERHIMemoryClass::DeviceLocal,
                                     .Heap        = nullptr } );
        }

        State.SetItemsPerIteration( static_cast<UInt64>( Count ) );
        for ( auto _ : State )
        {
            auto Plan = Defragmenter.BuildPlan( TSpan<const RHI::FRHIAllocation>( Allocations.data(), Allocations.size() ) );
            LUMEN_ASSERT( Plan.HasValue() );
            Benchmarks::DoNotOptimize( Plan->Moves.size() );
        }
    }

    /** @brief Polls a queue whose entries never complete: full scan under the lock, nothing ready. */
    LUMEN_BENCHMARK_ARGS( FRHIDeferredReleaseQueue, PollNothingReady, 100, 1000, 10000 )
    {
        const USize Count = static_cast<USize>( State.GetArgument() );
        RHI::FRHIDeferredReleaseQueue Queue;
        UInt64 CallbackCount = 0ULL;
        for ( USize Index = 0U; Index < Count; ++Index )
        {
            const RHI::FRHIExpected Enqueued = Queue.Enqueue( RHI::FRHITimelineValue{ 1000000ULL }, [&CallbackCount] () noexcept
            {
                ++CallbackCount;
            } );
            LUMEN_ASSERT( Enqueued.HasValue() );
        }

        State.SetItemsPerIteration( static_cast<UInt64>( Count ) );
        for ( auto _ : State )
        {
            const USize Polled = Queue.Poll( RHI::FRHITimelineValue{ 0ULL } );
            Benchmarks::DoNotOptimize( Polled );
        }
        Benchmarks::DoNotOptimize( CallbackCount );
    }

    /** @brief Enqueues Count instantly-complete entries and polls them all in one batch. */
    LUMEN_BENCHMARK_ARGS( FRHIDeferredReleaseQueue, EnqueueAndPollReady, 100, 1000, 10000 )
    {
        const USize Count = static_cast<USize>( State.GetArgument() );
        RHI::FRHIDeferredReleaseQueue Queue;
        UInt64 CallbackCount = 0ULL;

        State.SetItemsPerIteration( static_cast<UInt64>( Count ) );
        for ( auto _ : State )
        {
            for ( USize Index = 0U; Index < Count; ++Index )
            {
                const RHI::FRHIExpected Enqueued = Queue.Enqueue( RHI::FRHITimelineValue{ 0ULL }, [&CallbackCount] () noexcept
                {
                    ++CallbackCount;
                } );
                Benchmarks::DoNotOptimize( Enqueued.HasValue() );
            }
            const USize Polled = Queue.Poll( RHI::FRHITimelineValue{ 1ULL } );
            Benchmarks::DoNotOptimize( Polled );
        }
        Benchmarks::DoNotOptimize( CallbackCount );
    }

    /** @brief Polls an empty queue: lock acquisition plus the ready-vector allocation check. */
    LUMEN_BENCHMARK( FRHIDeferredReleaseQueue, PollEmpty )
    {
        RHI::FRHIDeferredReleaseQueue Queue;

        State.SetItemsPerIteration( 1ULL );
        for ( auto _ : State )
        {
            const USize Polled = Queue.Poll( RHI::FRHITimelineValue{ 1ULL } );
            Benchmarks::DoNotOptimize( Polled );
        }
    }

} // namespace

} // namespace Lumen

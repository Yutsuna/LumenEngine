/**
 * @file OpenGLSubmissionLatencyBenchmarks.cpp
 * @brief Wall-clock latency of empty OpenGL submissions: submit-to-semaphore-signal on the GL Executor, plus batched
 * drain throughput. Adapter-dependent; the reported adapter kind is recorded by the caller, never assumed here.
 */

#include <RHIOpenGL/Device/OpenGLContext.hpp>
#include <RHIOpenGL/Device/OpenGLDeviceContext.hpp>
#include <RHIOpenGL/RHIOpenGLModule.hpp>
#include <RHIOpenGL/Synchronization/OpenGLSemaphore.hpp>

#include <Benchmarks/Benchmark.hpp>
#include <Benchmarks/BenchmarkOptimizer.hpp>

#include <HAL/PlatformTime.hpp>

#include <Logging/Logger.hpp>

#include <RHI/Module/IRHIModule.hpp>
#include <RHI/Module/RHIAdapterInfo.hpp>
#include <RHI/Synchronization/IRHISemaphore.hpp>
#include <RHI/Synchronization/RHISemaphoreDesc.hpp>

#include <stdexcept>

namespace
{

LUMEN_LOG_DEFINE_CATEGORY( LogOpenGLSubmissionBenchmark, "OpenGLSubmissionBenchmark" );

} // namespace

namespace Lumen
{

namespace
{

    using namespace RHI;

    [[nodiscard]] TSharedRef<RHIOpenGL::FOpenGLDeviceContext> MakeDeviceContext ()
    {
        const TExpected<TSharedRef<IRHIModule>, FRHIError> Module = RHIOpenGL::CreateRHIOpenGLModule();
        LUMEN_ASSERT( Module.HasValue() );
        const TExpected<TVector<FRHIAdapterInfo>, FRHIError> Adapters = ( *Module )->EnumerateAdapters();
        LUMEN_ASSERT( Adapters.HasValue() and not Adapters->empty() );
        const TExpected<TSharedRef<RHIOpenGL::FOpenGLDeviceContext>, FRHIError> DeviceContext =
            RHIOpenGL::FOpenGLDeviceContext::Create( Adapters->front(), false, nullptr );
        LUMEN_ASSERT( DeviceContext.HasValue() );
        return *DeviceContext;
    }

    /** @brief Builds one empty submission signalling InSemaphore at InValue once its fence retires. */
    [[nodiscard]] RHIOpenGL::FOpenGLSubmission MakeEmptySubmission ( const TSharedPtr<IRHISemaphore> &InSemaphore,
                                                                     const UInt64 InValue ) noexcept
    {
        RHIOpenGL::FOpenGLSubmission Submission;
        Submission.Completion = { InValue };
        Submission.Replay     = [] () noexcept -> FRHIExpected
        {
            return {};
        };
        Submission.Signals.push_back( TPair<TSharedPtr<IRHISemaphore>, UInt64>( InSemaphore, InValue ) );
        return Submission;
    }

    /** @brief Sequential submit-then-wait pairs: exposes the idle wake quantum between fence creation and retirement. */
    LUMEN_MACRO_BENCHMARK( FOpenGLSubmission, EmptySubmitWaitLatency )
    {
        const TSharedRef<RHIOpenGL::FOpenGLDeviceContext> DeviceContext               = MakeDeviceContext();
        const TSharedRef<RHIOpenGL::FOpenGLContext> Executor                          = DeviceContext->GetExecutor();
        const TExpected<TSharedRef<RHIOpenGL::FOpenGLSemaphore>, FRHIError> Semaphore = RHIOpenGL::FOpenGLSemaphore::Create(
            DeviceContext, FRHISemaphoreDesc{ .Type = ERHISemaphoreType::Timeline, .InitialValue = 0ULL, .DebugName = {} },
            FRHIObjectId{ 1ULL } );
        LUMEN_ASSERT( Semaphore.HasValue() );
        const TSharedPtr<IRHISemaphore> Retained = *Semaphore;

        constexpr UInt64 PairCount = 100ULL;
        State.SetItemsPerIteration( PairCount );
        UInt64 NextValue = 0ULL;

        for ( auto _ : State )
        {
            UInt64 TotalWaitNanoseconds = 0ULL;
            UInt64 FailedWaitCount      = 0ULL;
            for ( UInt64 PairIndex = 0ULL; PairIndex < PairCount; ++PairIndex )
            {
                ++NextValue;
                RHIOpenGL::FOpenGLSubmission Submission = MakeEmptySubmission( Retained, NextValue );
                /* NOTE: the Submit call must stay out of any assert: LUMEN_ASSERT compiles its
                   condition away under NDEBUG, which silently turned this benchmark into a
                   0.5 s timeout measurement that never submitted anything. */
                const FRHIExpected Submitted = Executor->Submit( static_cast<RHIOpenGL::FOpenGLSubmission &&>( Submission ) );
                Benchmarks::DoNotOptimize( Submitted.HasValue() );
                const UInt64 Start = HAL::FPlatformTime::NowNanoseconds();
                /** NOTE: Short timeout on purpose: a wedged sequential path must fail fast, never hang the runner. */
                const FRHIExpected Waited = Retained->Wait( NextValue, 0.5 );
                TotalWaitNanoseconds += HAL::FPlatformTime::NowNanoseconds() - Start;
                if ( not Waited )
                {
                    ++FailedWaitCount;
                    break;
                }
            }
            Benchmarks::DoNotOptimize( TotalWaitNanoseconds );
            Benchmarks::DoNotOptimize( FailedWaitCount );
            if ( FailedWaitCount > 0ULL )
            {
                LUMEN_LOG_WARNING( LogOpenGLSubmissionBenchmark, "EmptySubmitWaitLatency: {} sequential wait(s) timed out",
                                   FailedWaitCount );
                /* NOTE: a warning alone let this benchmark "pass" while measuring a timeout
                   quantum; the thrown exception is recorded as the benchmark failure. */
                throw std::runtime_error( "EmptySubmitWaitLatency: sequential submit/wait timed out." );
            }
        }
    }

    /** @brief Submits Count empty submissions back-to-back, then waits for the last one: batched drain cost. */
    LUMEN_BENCHMARK_ARGS( FOpenGLSubmission, BurstDrain, 100, 1000 )
    {
        const USize Count                                                             = static_cast<USize>( State.GetArgument() );
        const TSharedRef<RHIOpenGL::FOpenGLDeviceContext> DeviceContext               = MakeDeviceContext();
        const TSharedRef<RHIOpenGL::FOpenGLContext> Executor                          = DeviceContext->GetExecutor();
        const TExpected<TSharedRef<RHIOpenGL::FOpenGLSemaphore>, FRHIError> Semaphore = RHIOpenGL::FOpenGLSemaphore::Create(
            DeviceContext, FRHISemaphoreDesc{ .Type = ERHISemaphoreType::Timeline, .InitialValue = 0ULL, .DebugName = {} },
            FRHIObjectId{ 1ULL } );
        LUMEN_ASSERT( Semaphore.HasValue() );
        const TSharedPtr<IRHISemaphore> Retained = *Semaphore;
        UInt64 NextValue                         = 0ULL;

        State.SetItemsPerIteration( static_cast<UInt64>( Count ) );
        for ( auto _ : State )
        {
            for ( USize Index = 0U; Index < Count; ++Index )
            {
                ++NextValue;
                RHIOpenGL::FOpenGLSubmission Submission = MakeEmptySubmission( Retained, NextValue );
                const FRHIExpected Submitted = Executor->Submit( static_cast<RHIOpenGL::FOpenGLSubmission &&>( Submission ) );
                Benchmarks::DoNotOptimize( Submitted.HasValue() );
            }
            const FRHIExpected Waited = Retained->Wait( NextValue, 30.0 );
            Benchmarks::DoNotOptimize( Waited.HasValue() );
            if ( not Waited )
            {
                throw std::runtime_error( "BurstDrain: batched drain wait timed out." );
            }
        }
    }

} // namespace

} // namespace Lumen

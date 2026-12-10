/**
 * @file RHIValidationReporterBenchmarks.cpp
 * @brief CPU cost of validation reporting with deduplication on and off; the sink is a counting no-op.
 */

#include <Validation/RHIValidationReporter.hpp>

#include <Benchmarks/Benchmark.hpp>
#include <Benchmarks/BenchmarkOptimizer.hpp>

#include <RHI/Debug/IRHIDebugSink.hpp>
#include <RHI/Types/IRHIObject.hpp>
#include <RHI/Validation/RHIValidationDesc.hpp>

#include <Templates/Vector.hpp>

namespace Lumen
{

namespace
{

    /** @brief Counting sink; messages are dropped after the counter increments. */
    class FCountingDebugSink final : public RHI::IRHIDebugSink
    {
    public:

        void Emit ( const RHI::FRHIDebugMessage &InMessage ) noexcept override
        {
            Benchmarks::DoNotOptimize( InMessage.Severity );
            ++EmittedCount;
        }

        UInt64 EmittedCount = 0ULL;
    };

    /** @brief Minimal RHI object carrying only a distinct identifier for dedup keys. */
    class FFakeRHIObject final : public RHI::IRHIObject
    {
    public:

        explicit FFakeRHIObject ( const UInt64 InIdValue ) noexcept : IdValue( InIdValue )
        {
            /* */
        }

        [[nodiscard]] RHI::FRHIObjectId GetId () const noexcept override
        {
            return RHI::FRHIObjectId{ .Value = IdValue };
        }

        [[nodiscard]] FString GetDebugName () const noexcept override
        {
            return FString{};
        }

        void SetDebugName ( const FStringView InName ) noexcept override
        {
            Benchmarks::DoNotOptimize( InName.size() );
        }

        [[nodiscard]] UInt64 GetBackendTypeTag () const noexcept override
        {
            return 0ULL;
        }

    private:

        UInt64 IdValue;
    };

    /** @brief Repeated report of the same (code, object) pair: dedup-hit path under the reporter mutex. */
    LUMEN_BENCHMARK( FRHIValidationReporter, ReportDuplicate )
    {
        FCountingDebugSink Sink;
        const RHI::FRHIValidationDesc Desc{
            .Sink = &Sink, .MinimumSeverity = RHI::ERHIDebugSeverity::Info, .bDeduplicateMessages = true };
        const RHI::FRHIValidationReporter Reporter( Desc );
        const FFakeRHIObject Object( 42ULL );

        State.SetItemsPerIteration( 1ULL );
        for ( auto _ : State )
        {
            Reporter.Report( RHI::ERHIValidationMessageCode::InvalidDescriptor, "Invalid descriptor", &Object );
        }
        Benchmarks::DoNotOptimize( Sink.EmittedCount );
    }

    /** @brief First report for Count distinct objects against a fresh reporter: dedup-miss growth path. */
    LUMEN_BENCHMARK_ARGS( FRHIValidationReporter, ReportDistinct, 100, 1000, 10000 )
    {
        const USize Count = static_cast<USize>( State.GetArgument() );
        FCountingDebugSink Sink;
        const RHI::FRHIValidationDesc Desc{
            .Sink = &Sink, .MinimumSeverity = RHI::ERHIDebugSeverity::Info, .bDeduplicateMessages = true };
        TVector<FFakeRHIObject> Objects;
        Objects.reserve( Count );
        for ( USize Index = 0U; Index < Count; ++Index )
        {
            Objects.emplace_back( static_cast<UInt64>( Index + 1ULL ) );
        }

        State.SetItemsPerIteration( static_cast<UInt64>( Count ) );
        for ( auto _ : State )
        {
            const RHI::FRHIValidationReporter Reporter( Desc );
            for ( const FFakeRHIObject &Object : Objects )
            {
                Reporter.Report( RHI::ERHIValidationMessageCode::InvalidDescriptor, "Invalid descriptor", &Object );
            }
        }
        Benchmarks::DoNotOptimize( Sink.EmittedCount );
    }

    /** @brief Repeated report without deduplication: FRHIDebugMessage construction and sink emission per call. */
    LUMEN_BENCHMARK( FRHIValidationReporter, ReportWithoutDedup )
    {
        FCountingDebugSink Sink;
        const RHI::FRHIValidationDesc Desc{
            .Sink = &Sink, .MinimumSeverity = RHI::ERHIDebugSeverity::Info, .bDeduplicateMessages = false };
        const RHI::FRHIValidationReporter Reporter( Desc );
        const FFakeRHIObject Object( 42ULL );

        State.SetItemsPerIteration( 1ULL );
        for ( auto _ : State )
        {
            Reporter.Report( RHI::ERHIValidationMessageCode::InvalidDescriptor, "Invalid descriptor", &Object );
        }
        Benchmarks::DoNotOptimize( Sink.EmittedCount );
    }

} // namespace

} // namespace Lumen

/**
 * @file OpenGLQueueSubmitBenchmarks.cpp
 * @brief Real queue path cost: IRHIQueue::Submit of a minimal clear list (record + submit +
 *        completion wait), sequential and burst variants, each also runnable through the
 *        validation decorator for an explicit off/on cost pair. Complements the raw executor
 *        benchmarks in Device/OpenGLSubmissionLatencyBenchmarks.cpp, which bypass the queue.
 */

#include <RHIOpenGL/RHIOpenGLModule.hpp>

#include <Benchmarks/Benchmark.hpp>
#include <Benchmarks/BenchmarkOptimizer.hpp>

#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Module/IRHIModule.hpp>
#include <RHI/Module/RHIAdapterInfo.hpp>
#include <RHI/Module/RHIDeviceDesc.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Queue/RHISubmitDesc.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <RHI/Resources/RHIResourceUsage.hpp>
#include <RHI/Types/RHIError.hpp>
#include <RHI/Validation/RHIValidation.hpp>
#include <RHI/Validation/RHIValidationDesc.hpp>

#include <format>
#include <stdexcept>

namespace Lumen
{

namespace
{

    using namespace RHI;

    void RequireOk ( const FRHIExpected &InResult, const char *InOperation )
    {
        if ( not InResult )
        {
            throw std::runtime_error(
                std::format( "OpenGLQueueSubmitBenchmarks: {} failed: {}", InOperation, InResult.Error().Message ) );
        }
    }

    template <typename ValueType>
    [[nodiscard]] ValueType RequireValue ( TExpected<ValueType, FRHIError> &&InResult, const char *InOperation )
    {
        if ( not InResult )
        {
            throw std::runtime_error(
                std::format( "OpenGLQueueSubmitBenchmarks: {} failed: {}", InOperation, InResult.Error().Message ) );
        }
        return static_cast<ValueType &&>( *InResult );
    }

    /** @brief Creates a real device through the public module surface; optionally validation-wrapped. */
    [[nodiscard]] TSharedRef<IRHIDevice> MakeBenchDevice ( const Bool bValidate )
    {
        const TSharedRef<IRHIModule> Module = RequireValue( RHIOpenGL::CreateRHIOpenGLModule(), "CreateRHIOpenGLModule" );
        TVector<FRHIAdapterInfo> Adapters   = RequireValue( Module->EnumerateAdapters(), "EnumerateAdapters" );
        if ( Adapters.empty() )
        {
            throw std::runtime_error( "OpenGLQueueSubmitBenchmarks: no adapter enumerated." );
        }
        FRHIDeviceDesc Desc;
        Desc.AdapterId                = TOptional<UInt64>{ Adapters.front().AdapterId };
        TSharedRef<IRHIDevice> Device = RequireValue( Module->CreateDevice( Desc ), "CreateDevice" );
        if ( bValidate )
        {
            Device = RequireValue( WrapRHIDevice( Device, FRHIValidationDesc{} ), "WrapRHIDevice" );
        }
        return Device;
    }

    struct FQueueFixture final
    {
        TSharedRef<IRHIDevice> Device;
        TSharedRef<IRHIQueue> Queue;
        TSharedRef<IRHICommandAllocator> Allocator;
        TVector<TSharedRef<IRHICommandList>> Lists;
        TSharedRef<IRHITextureView> TargetView;
        UInt64 NextCompletion = 0ULL;
    };

    [[nodiscard]] FQueueFixture MakeQueueFixture ( const Bool bValidate, const USize InListCount )
    {
        TSharedRef<IRHIDevice> Device = MakeBenchDevice( bValidate );
        TSharedRef<IRHIQueue> Queue   = RequireValue( Device->GetQueue( ERHIQueueType::Graphics, 0U ), "GetQueue" );

        const TSharedRef<IRHITexture> Color = RequireValue( Device->CreateTexture( { .Extent = { 16U, 16U, 1U },
                                                                                     .Format = ERHIFormat::RGBA8Unorm,
                                                                                     .Usage  = ERHIResourceUsage::RenderTarget,
                                                                                     .OptimizedClear = {} } ),
                                                            "CreateTexture" );
        FRHITextureViewDesc ViewDesc;
        ViewDesc.Texture                       = Color;
        TSharedRef<IRHITextureView> TargetView = RequireValue( Device->CreateTextureView( ViewDesc ), "CreateTextureView" );

        TSharedRef<IRHICommandAllocator> Allocator =
            RequireValue( Device->CreateCommandAllocator( ERHIQueueType::Graphics ), "CreateCommandAllocator" );
        TVector<TSharedRef<IRHICommandList>> Lists;
        Lists.reserve( InListCount );
        for ( USize ListIndex = 0U; ListIndex < InListCount; ++ListIndex )
        {
            Lists.push_back( RequireValue( Device->CreateCommandList( Allocator ), "CreateCommandList" ) );
        }
        return FQueueFixture{ .Device     = static_cast<TSharedRef<IRHIDevice> &&>( Device ),
                              .Queue      = static_cast<TSharedRef<IRHIQueue> &&>( Queue ),
                              .Allocator  = static_cast<TSharedRef<IRHICommandAllocator> &&>( Allocator ),
                              .Lists      = static_cast<TVector<TSharedRef<IRHICommandList>> &&>( Lists ),
                              .TargetView = static_cast<TSharedRef<IRHITextureView> &&>( TargetView ) };
    }

    /** @brief Records one minimal clear-only stream into InList (recycled by the caller beforehand). */
    void RecordClearList ( FQueueFixture &InFixture, const TSharedRef<IRHICommandList> &InList )
    {
        RequireOk( InList->Begin(), "Begin" );
        FRHIRenderingDesc Rendering;
        Rendering.Area = { 0, 0, 16U, 16U };
        FRHIRenderingAttachment Attachment;
        Attachment.View       = InFixture.TargetView;
        Attachment.LoadOp     = ERHIRenderingLoadOp::Clear;
        Attachment.ClearValue = FRHIColorClearValue{ .Color = { 0.0F, 0.0F, 0.0F, 1.0F } };
        Rendering.ColorAttachments.push_back( Attachment );
        RequireOk( InList->BeginRendering( Rendering ), "BeginRendering" );
        RequireOk( InList->EndRendering(), "EndRendering" );
        RequireOk( InList->End(), "End" );
    }

    /** @brief PairCount sequential record+submit+wait cycles on the fixture's single list. */
    void RunSequentialSubmits ( FQueueFixture &InFixture, const UInt64 InPairCount )
    {
        const TSharedRef<IRHICommandList> &List = InFixture.Lists.front();
        for ( UInt64 PairIndex = 0ULL; PairIndex < InPairCount; ++PairIndex )
        {
            RequireOk( InFixture.Allocator->Reset( InFixture.Queue->GetCompletedValue() ), "CommandAllocator::Reset" );
            RecordClearList( InFixture, List );
            FRHISubmitDesc Submit;
            Submit.CommandLists = { List };
            Submit.Completion   = { ++InFixture.NextCompletion };
            RequireOk( InFixture.Queue->Submit( Submit ), "Queue::Submit" );
            RequireOk( InFixture.Queue->Wait( Submit.Completion, 30.0 ), "Queue::Wait" );
        }
    }

    /** @brief Sequential real-queue submit latency: record a clear, submit, wait, repeat. */
    LUMEN_MACRO_BENCHMARK( FOpenGLQueue, SubmitSequential )
    {
        FQueueFixture Fixture      = MakeQueueFixture( false, 1U );
        constexpr UInt64 PairCount = 100ULL;
        State.SetItemsPerIteration( PairCount );
        for ( auto _ : State )
        {
            RunSequentialSubmits( Fixture, PairCount );
        }
    }

    /** @brief Same sequential workload through the validation decorator (off/on pair with SubmitSequential). */
    LUMEN_MACRO_BENCHMARK( FOpenGLQueue, SubmitSequentialValidated )
    {
        FQueueFixture Fixture      = MakeQueueFixture( true, 1U );
        constexpr UInt64 PairCount = 100ULL;
        State.SetItemsPerIteration( PairCount );
        for ( auto _ : State )
        {
            RunSequentialSubmits( Fixture, PairCount );
        }
    }

    /** @brief Burst real-queue drain: record and submit Count lists back-to-back, then wait for the last. */
    LUMEN_MACRO_BENCHMARK_ARGS( FOpenGLQueue, SubmitBurst, 100, 1000 )
    {
        const USize Count     = static_cast<USize>( State.GetArgument() );
        FQueueFixture Fixture = MakeQueueFixture( false, Count );
        State.SetItemsPerIteration( static_cast<UInt64>( Count ) );
        for ( auto _ : State )
        {
            RequireOk( Fixture.Allocator->Reset( Fixture.Queue->GetCompletedValue() ), "CommandAllocator::Reset" );
            for ( const TSharedRef<IRHICommandList> &List : Fixture.Lists )
            {
                RecordClearList( Fixture, List );
            }
            for ( const TSharedRef<IRHICommandList> &List : Fixture.Lists )
            {
                FRHISubmitDesc Submit;
                Submit.CommandLists = { List };
                Submit.Completion   = { ++Fixture.NextCompletion };
                RequireOk( Fixture.Queue->Submit( Submit ), "Queue::Submit" );
            }
            RequireOk( Fixture.Queue->Wait( FRHITimelineValue{ Fixture.NextCompletion }, 30.0 ), "Queue::Wait" );
        }
    }

} // namespace

} // namespace Lumen

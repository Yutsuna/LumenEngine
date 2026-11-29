/**
 * @file RHIValidationConformanceTests.cpp
 * @brief Replays portable conformance scenarios with validation enabled.
 */

#include <Device/RHIConformanceDeviceFactory.hpp>

#include <RHI/Bindings/IRHIBindingSet.hpp>
#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Queries/IRHIQueryPool.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Resources/RHIBufferDesc.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace RHI
{

    namespace
    {

        LUMEN_TEST( RHIValidationConformance, CopiesSubmitsAndRecyclesWithValidation )
        {
            TExpected<TSharedRef<IRHIDevice>, FRHIError> DeviceResult =
                Tests::GetRHIConformanceDeviceFactory().CreateDevice( true );
            LUMEN_CHECK_HAS_VALUE( DeviceResult );
            TSharedRef<IRHIDevice> Device = *DeviceResult;

            const TExpected<TSharedRef<IRHIBuffer>, FRHIError> SourceBufferResult =
                Device->CreateBuffer( { .Size = 64ULL, .Usage = ERHIResourceUsage::CopySource } );
            LUMEN_CHECK_HAS_VALUE( SourceBufferResult );
            const TSharedRef<IRHIBuffer> &Source = *SourceBufferResult;
            const TExpected<TSharedRef<IRHIBuffer>, FRHIError> DestinationBufferResult =
                Device->CreateBuffer( { .Size = 64ULL, .Usage = ERHIResourceUsage::CopyDestination } );
            LUMEN_CHECK_HAS_VALUE( DestinationBufferResult );
            const TSharedRef<IRHIBuffer> &Destination = *DestinationBufferResult;
            const TExpected<TSharedRef<IRHICommandAllocator>, FRHIError> AllocatorResult =
                Device->CreateCommandAllocator( ERHIQueueType::Graphics );
            LUMEN_CHECK_HAS_VALUE( AllocatorResult );
            const TSharedRef<IRHICommandAllocator> &Allocator                  = *AllocatorResult;
            const TExpected<TSharedRef<IRHICommandList>, FRHIError> ListResult = Device->CreateCommandList( Allocator );
            LUMEN_CHECK_HAS_VALUE( ListResult );
            TSharedRef<IRHICommandList> List = *ListResult;
            LUMEN_CHECK_TRUE( List->Begin().HasValue() );
            LUMEN_CHECK_TRUE( List->CopyBuffer( Source, Destination, { .Size = 64ULL } ).HasValue() );
            LUMEN_CHECK_TRUE( List->End().HasValue() );
            const TExpected<TSharedRef<IRHIQueue>, FRHIError> QueueResult = Device->GetQueue( ERHIQueueType::Graphics, 0U );
            LUMEN_CHECK_HAS_VALUE( QueueResult );
            const TSharedRef<IRHIQueue> &Queue = *QueueResult;
            FRHISubmitDesc Submit;
            Submit.CommandLists = { List };
            Submit.Completion   = { 1ULL };
            LUMEN_CHECK_TRUE( Queue->Submit( Submit ).HasValue() );
            LUMEN_CHECK_TRUE( Queue->Wait( { 1ULL }, 1.0 ).HasValue() );
            LUMEN_CHECK_EQ( List->GetState(), ERHICommandListState::Executable );
            LUMEN_CHECK_TRUE( Allocator->Reset( Queue->GetCompletedValue() ).HasValue() );
            LUMEN_CHECK_EQ( List->GetState(), ERHICommandListState::Initial );
        }

        LUMEN_TEST( RHIValidationConformance, PreservesBindingAndQueryResults )
        {
            TExpected<TSharedRef<IRHIDevice>, FRHIError> DeviceResult =
                Tests::GetRHIConformanceDeviceFactory().CreateDevice( true );
            LUMEN_CHECK_HAS_VALUE( DeviceResult );
            TSharedRef<IRHIDevice> Device = *DeviceResult;

            FRHIBindingLayoutDesc LayoutDesc;
            LayoutDesc.Entries.push_back( { .Slot = 0U, .Type = ERHIBindingType::ReadOnlyBuffer } );
            const TExpected<TSharedRef<IRHIBindingLayout>, FRHIError> LayoutResult = Device->CreateBindingLayout( LayoutDesc );
            LUMEN_CHECK_HAS_VALUE( LayoutResult );
            const TSharedRef<IRHIBindingLayout> &Layout                      = *LayoutResult;
            const TExpected<TSharedRef<IRHIBindingSet>, FRHIError> SetResult = Device->CreateBindingSet( Layout );
            LUMEN_CHECK_HAS_VALUE( SetResult );
            const TSharedRef<IRHIBindingSet> &Set = *SetResult;
            const TExpected<TSharedRef<IRHIBuffer>, FRHIError> BufferResult =
                Device->CreateBuffer( { .Size = 64ULL, .Usage = ERHIResourceUsage::ShaderResource } );
            LUMEN_CHECK_HAS_VALUE( BufferResult );
            const TSharedRef<IRHIBuffer> &Buffer = *BufferResult;
            FRHIBindingWrite Write;
            Write.Resource = FRHIBufferBinding{ .Buffer = Buffer };
            LUMEN_CHECK_TRUE( Set->Write( TSpan<const FRHIBindingWrite>( &Write, 1U ) ).HasValue() );
            FRHIQueryPoolDesc QueryDesc;
            QueryDesc.Count                                                  = 2U;
            const TExpected<TSharedRef<IRHIQueryPool>, FRHIError> PoolResult = Device->CreateQueryPool( QueryDesc );
            LUMEN_CHECK_HAS_VALUE( PoolResult );
            const TSharedRef<IRHIQueryPool> &Pool = *PoolResult;
            const TExpected<TSharedRef<IRHICommandAllocator>, FRHIError> AllocatorResult =
                Device->CreateCommandAllocator( ERHIQueueType::Graphics );
            LUMEN_CHECK_HAS_VALUE( AllocatorResult );
            const TSharedRef<IRHICommandAllocator> &Allocator                  = *AllocatorResult;
            const TExpected<TSharedRef<IRHICommandList>, FRHIError> ListResult = Device->CreateCommandList( Allocator );
            LUMEN_CHECK_HAS_VALUE( ListResult );
            TSharedRef<IRHICommandList> List = *ListResult;
            LUMEN_CHECK_TRUE( List->Begin().HasValue() );
            LUMEN_CHECK_TRUE( List->BeginQuery( Pool, 0U ).HasValue() );
            LUMEN_CHECK_TRUE( List->EndQuery( Pool, 0U ).HasValue() );
            LUMEN_CHECK_TRUE( List->BeginQuery( Pool, 1U ).HasValue() );
            LUMEN_CHECK_TRUE( List->EndQuery( Pool, 1U ).HasValue() );
            LUMEN_CHECK_TRUE( List->End().HasValue() );
            const TExpected<TSharedRef<IRHIQueue>, FRHIError> QueueResult = Device->GetQueue( ERHIQueueType::Graphics, 0U );
            LUMEN_CHECK_HAS_VALUE( QueueResult );
            const TSharedRef<IRHIQueue> &Queue = *QueueResult;
            FRHISubmitDesc Submit;
            Submit.CommandLists = { List };
            Submit.Completion   = { 1ULL };
            LUMEN_CHECK_TRUE( Queue->Submit( Submit ).HasValue() );
            LUMEN_CHECK_TRUE( Queue->WaitIdle().HasValue() );
            TArray<UInt64, 2U> Results = {};
            LUMEN_CHECK_TRUE( Pool->ReadResults( 0U, 2U, Results, Queue->GetCompletedValue() ).HasValue() );
        }

    } // namespace

} // namespace RHI

} // namespace Lumen

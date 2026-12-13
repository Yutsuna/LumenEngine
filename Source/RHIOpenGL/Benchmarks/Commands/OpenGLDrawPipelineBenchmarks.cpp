/**
 * @file OpenGLDrawPipelineBenchmarks.cpp
 * @brief CPU cost of the draw path per draw: command recording alone, and recording plus queue
 *        submission, replay on the GL Executor, and completion wait (serialized per iteration).
 *        The difference between the two approximates replay+submit+wait; both include recording.
 */

#include <RHIOpenGL/RHIOpenGLModule.hpp>

#include <Benchmarks/Benchmark.hpp>
#include <Benchmarks/BenchmarkOptimizer.hpp>

#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Memory/IRHIUploadAllocator.hpp>
#include <RHI/Memory/RHIMemoryClass.hpp>
#include <RHI/Module/IRHIModule.hpp>
#include <RHI/Module/RHIAdapterInfo.hpp>
#include <RHI/Module/RHIDeviceDesc.hpp>
#include <RHI/Pipelines/IRHIPipeline.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPipelineLayoutDesc.hpp>
#include <RHI/Pipelines/RHIRasterizerState.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Queue/RHISubmitDesc.hpp>
#include <RHI/Resources/IRHIBuffer.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <RHI/Resources/RHIResourceUsage.hpp>
#include <RHI/Shaders/IRHIShader.hpp>
#include <RHI/Shaders/RHIShaderDesc.hpp>
#include <RHI/Types/RHIError.hpp>
#include <RHI/Types/RHIResourceState.hpp>
#include <RHI/Types/RHIShaderFormat.hpp>
#include <RHI/Types/RHIShaderStage.hpp>
#include <RHI/Validation/RHIValidation.hpp>
#include <RHI/Validation/RHIValidationDesc.hpp>

#include <cstring>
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
                std::format( "OpenGLDrawPipelineBenchmarks: {} failed: {}", InOperation, InResult.Error().Message ) );
        }
    }

    template <typename ValueType>
    [[nodiscard]] ValueType RequireValue ( TExpected<ValueType, FRHIError> &&InResult, const char *InOperation )
    {
        if ( not InResult )
        {
            throw std::runtime_error(
                std::format( "OpenGLDrawPipelineBenchmarks: {} failed: {}", InOperation, InResult.Error().Message ) );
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
            throw std::runtime_error( "OpenGLDrawPipelineBenchmarks: no adapter enumerated." );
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

    struct FDrawFixture final
    {
        TSharedRef<IRHIDevice> Device;
        TSharedRef<IRHIQueue> Queue;
        TSharedRef<IRHICommandAllocator> Allocator;
        TSharedRef<IRHICommandList> List;
        TSharedRef<IRHIPipeline> Pipeline;
        TSharedRef<IRHIBuffer> VertexBuffer;
        TSharedRef<IRHIBuffer> IndexBuffer;
        TSharedRef<IRHITextureView> TargetView;
        UInt64 NextCompletion = 0ULL;
    };

    [[nodiscard]] FDrawFixture MakeDrawFixture ( const Bool bValidate )
    {
        TSharedRef<IRHIDevice> Device = MakeBenchDevice( bValidate );
        TSharedRef<IRHIQueue> Queue   = RequireValue( Device->GetQueue( ERHIQueueType::Graphics, 0U ), "GetQueue" );

        const TVector<Byte> VertexSource = [] () noexcept
        {
            const char *const Source = "#version 460 core\nlayout(location = 0) in vec3 inPosition;\nvoid main() { "
                                       "gl_Position = vec4( inPosition, 1.0 ); }\n";
            return TVector<Byte>( reinterpret_cast<const Byte *>( Source ),
                                  reinterpret_cast<const Byte *>( Source ) + std::strlen( Source ) );
        }();
        const TVector<Byte> PixelSource = [] () noexcept
        {
            const char *const Source = "#version 460 core\nlayout(location = 0) out vec4 outColor;\nvoid main() { "
                                       "outColor = vec4( 1.0, 0.0, 0.0, 1.0 ); }\n";
            return TVector<Byte>( reinterpret_cast<const Byte *>( Source ),
                                  reinterpret_cast<const Byte *>( Source ) + std::strlen( Source ) );
        }();

        FRHIShaderDesc VertexDesc;
        VertexDesc.Bytecode                       = VertexSource;
        VertexDesc.Stage                          = ERHIShaderStage::Vertex;
        VertexDesc.EntryPoint                     = "main";
        VertexDesc.Format                         = ERHIShaderFormat::Source;
        const TSharedRef<IRHIShader> VertexShader = RequireValue( Device->CreateShader( VertexDesc ), "CreateShader(vertex)" );

        FRHIShaderDesc PixelDesc;
        PixelDesc.Bytecode                       = PixelSource;
        PixelDesc.Stage                          = ERHIShaderStage::Pixel;
        PixelDesc.EntryPoint                     = "main";
        PixelDesc.Format                         = ERHIShaderFormat::Source;
        const TSharedRef<IRHIShader> PixelShader = RequireValue( Device->CreateShader( PixelDesc ), "CreateShader(pixel)" );

        const TSharedRef<IRHIPipelineLayout> Layout = RequireValue( Device->CreatePipelineLayout( {} ), "CreatePipelineLayout" );

        FRHIGraphicsPipelineDesc PipelineDesc;
        PipelineDesc.VertexShader         = VertexShader;
        PipelineDesc.PixelShader          = PixelShader;
        PipelineDesc.Layout               = Layout;
        PipelineDesc.ColorFormats         = { ERHIFormat::RGBA8Unorm };
        PipelineDesc.Rasterizer.Cull      = ERHICullMode::None;
        PipelineDesc.Rasterizer.FrontFace = ERHIFrontFace::CounterClockwise;
        PipelineDesc.VertexLayout.Buffers.push_back( { .Slot = 0U, .Stride = 12U, .Rate = ERHIVertexInputRate::Vertex } );
        PipelineDesc.VertexLayout.Attributes.push_back(
            { .Location = 0U, .BufferSlot = 0U, .Format = ERHIFormat::RGB32Float, .Offset = 0U } );
        TSharedRef<IRHIPipeline> Pipeline =
            RequireValue( Device->CreateGraphicsPipeline( PipelineDesc ), "CreateGraphicsPipeline" );

        const Float32 Positions[] = { -0.8F, -0.8F, 0.0F, 0.8F, -0.8F, 0.0F, 0.0F, 0.8F, 0.0F };
        const UInt32 Indices[]    = { 0U, 1U, 2U };
        const UInt64 VertexBytes  = static_cast<UInt64>( sizeof( Positions ) );
        const UInt64 IndexBytes   = static_cast<UInt64>( sizeof( Indices ) );
        TSharedRef<IRHIBuffer> VertexBuffer =
            RequireValue( Device->CreateBuffer( { .Size  = VertexBytes,
                                                  .Usage = ERHIResourceUsage::VertexBuffer | ERHIResourceUsage::CopyDestination,
                                                  .MemoryClass  = ERHIMemoryClass::DeviceLocal,
                                                  .InitialState = ERHIResourceState::Common } ),
                          "CreateBuffer(vertex)" );
        TSharedRef<IRHIBuffer> IndexBuffer =
            RequireValue( Device->CreateBuffer( { .Size  = IndexBytes,
                                                  .Usage = ERHIResourceUsage::IndexBuffer | ERHIResourceUsage::CopyDestination,
                                                  .MemoryClass  = ERHIMemoryClass::DeviceLocal,
                                                  .InitialState = ERHIResourceState::Common } ),
                          "CreateBuffer(index)" );

        const TSharedRef<IRHITexture> Color =
            RequireValue( Device->CreateTexture( { .Extent = { 16U, 16U, 1U },
                                                   .Format = ERHIFormat::RGBA8Unorm,
                                                   .Usage  = ERHIResourceUsage::RenderTarget | ERHIResourceUsage::CopySource,
                                                   .OptimizedClear = {} } ),
                          "CreateTexture" );
        FRHITextureViewDesc ViewDesc;
        ViewDesc.Texture                       = Color;
        TSharedRef<IRHITextureView> TargetView = RequireValue( Device->CreateTextureView( ViewDesc ), "CreateTextureView" );

        /* One-time upload through a staging allocator, completed before any timed iteration. */
        const TSharedRef<IRHIUploadAllocator> UploadAllocator =
            RequireValue( Device->CreateUploadAllocator( VertexBytes + IndexBytes ), "CreateUploadAllocator" );
        const FRHIUploadAllocation Staging =
            RequireValue( UploadAllocator->Allocate(
                              { .Size = VertexBytes + IndexBytes, .Alignment = 16ULL, .MemoryClass = ERHIMemoryClass::Upload } ),
                          "UploadAllocate" );
        std::memcpy( Staging.MappedData.data(), Positions, sizeof( Positions ) );
        std::memcpy( Staging.MappedData.data() + VertexBytes, Indices, sizeof( Indices ) );

        const TSharedRef<IRHICommandAllocator> SetupAllocator =
            RequireValue( Device->CreateCommandAllocator( ERHIQueueType::Graphics ), "CreateCommandAllocator(setup)" );
        const TSharedRef<IRHICommandList> SetupList =
            RequireValue( Device->CreateCommandList( SetupAllocator ), "CreateCommandList(setup)" );
        RequireOk( SetupList->Begin(), "Begin(setup)" );
        RequireOk( SetupList->CopyBuffer( Staging.Buffer, VertexBuffer, { .Size = VertexBytes } ), "CopyBuffer(vertex)" );
        RequireOk( SetupList->CopyBuffer( Staging.Buffer, IndexBuffer, { .SourceOffset = VertexBytes, .Size = IndexBytes } ),
                   "CopyBuffer(index)" );
        RequireOk( SetupList->End(), "End(setup)" );
        FRHISubmitDesc SetupSubmit;
        SetupSubmit.CommandLists = { SetupList };
        SetupSubmit.Completion   = { 1ULL };
        RequireOk( Queue->Submit( SetupSubmit ), "Submit(setup)" );
        RequireOk( Queue->Wait( SetupSubmit.Completion, 30.0 ), "Wait(setup)" );

        TSharedRef<IRHICommandAllocator> Allocator =
            RequireValue( Device->CreateCommandAllocator( ERHIQueueType::Graphics ), "CreateCommandAllocator" );
        TSharedRef<IRHICommandList> List = RequireValue( Device->CreateCommandList( Allocator ), "CreateCommandList" );
        return FDrawFixture{ .Device         = static_cast<TSharedRef<IRHIDevice> &&>( Device ),
                             .Queue          = static_cast<TSharedRef<IRHIQueue> &&>( Queue ),
                             .Allocator      = static_cast<TSharedRef<IRHICommandAllocator> &&>( Allocator ),
                             .List           = static_cast<TSharedRef<IRHICommandList> &&>( List ),
                             .Pipeline       = static_cast<TSharedRef<IRHIPipeline> &&>( Pipeline ),
                             .VertexBuffer   = static_cast<TSharedRef<IRHIBuffer> &&>( VertexBuffer ),
                             .IndexBuffer    = static_cast<TSharedRef<IRHIBuffer> &&>( IndexBuffer ),
                             .TargetView     = static_cast<TSharedRef<IRHITextureView> &&>( TargetView ),
                             .NextCompletion = 1ULL };
    }

    /** @brief Records DrawCount draws (pipeline + bindings + indexed draw each) into the fixture list. */
    void RecordDraws ( FDrawFixture &InFixture, const USize InDrawCount, const Bool bSubmitAndWait )
    {
        RequireOk( InFixture.Allocator->Reset( bSubmitAndWait ? InFixture.Queue->GetCompletedValue() : FRHITimelineValue{} ),
                   "CommandAllocator::Reset" );
        RequireOk( InFixture.List->Begin(), "Begin" );

        FRHIRenderingDesc Rendering;
        Rendering.Area = { 0, 0, 16U, 16U };
        FRHIRenderingAttachment Attachment;
        Attachment.View       = InFixture.TargetView;
        Attachment.LoadOp     = ERHIRenderingLoadOp::Clear;
        Attachment.ClearValue = FRHIColorClearValue{ .Color = { 0.0F, 0.0F, 0.0F, 1.0F } };
        Rendering.ColorAttachments.push_back( Attachment );
        RequireOk( InFixture.List->BeginRendering( Rendering ), "BeginRendering" );
        for ( USize DrawIndex = 0U; DrawIndex < InDrawCount; ++DrawIndex )
        {
            RequireOk( InFixture.List->SetPipeline( InFixture.Pipeline ), "SetPipeline" );
            RequireOk( InFixture.List->SetVertexBuffer( 0U, InFixture.VertexBuffer, 0ULL ), "SetVertexBuffer" );
            RequireOk( InFixture.List->SetIndexBuffer( InFixture.IndexBuffer, 0ULL, ERHIIndexFormat::Index32 ),
                       "SetIndexBuffer" );
            RequireOk( InFixture.List->DrawIndexed( FRHIDrawIndexedArguments{ .IndexCount = 3U } ), "DrawIndexed" );
        }
        RequireOk( InFixture.List->EndRendering(), "EndRendering" );
        RequireOk( InFixture.List->End(), "End" );

        if ( bSubmitAndWait )
        {
            FRHISubmitDesc Submit;
            Submit.CommandLists = { InFixture.List };
            Submit.Completion   = { ++InFixture.NextCompletion };
            RequireOk( InFixture.Queue->Submit( Submit ), "Queue::Submit" );
            RequireOk( InFixture.Queue->Wait( Submit.Completion, 30.0 ), "Queue::Wait" );
        }
    }

    /** @brief Recording cost only: per iteration the stream is recycled and DrawCount draws are recorded. */
    LUMEN_MACRO_BENCHMARK_ARGS( FOpenGLDrawPipeline, RecordDraws, 10, 100, 1000 )
    {
        const USize DrawCount = static_cast<USize>( State.GetArgument() );
        FDrawFixture Fixture  = MakeDrawFixture( false );
        State.SetItemsPerIteration( static_cast<UInt64>( DrawCount ) );
        for ( auto _ : State )
        {
            RecordDraws( Fixture, DrawCount, false );
        }
    }

    /** @brief Recording + queue submission + replay + completion wait, serialized per iteration. */
    LUMEN_MACRO_BENCHMARK_ARGS( FOpenGLDrawPipeline, RecordSubmitWaitDraws, 10, 100, 1000 )
    {
        const USize DrawCount = static_cast<USize>( State.GetArgument() );
        FDrawFixture Fixture  = MakeDrawFixture( false );
        State.SetItemsPerIteration( static_cast<UInt64>( DrawCount ) );
        for ( auto _ : State )
        {
            RecordDraws( Fixture, DrawCount, true );
        }
    }

} // namespace

} // namespace Lumen

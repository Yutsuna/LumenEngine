/**
 * @file OpenGLReadbackTests.cpp
 * @brief Functional coverage of the texture-to-readback copy path on a real GL device.
 */

#include "Device/RHIConformanceDeviceFactory.hpp"

#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Memory/IRHIReadbackAllocator.hpp>
#include <RHI/Memory/IRHIUploadAllocator.hpp>
#include <RHI/Memory/RHIMemoryClass.hpp>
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
#include <RHI/Types/RHIResourceState.hpp>
#include <RHI/Types/RHIShaderFormat.hpp>
#include <RHI/Types/RHIShaderStage.hpp>
#include <Tests/UnitTest.hpp>

#include <cstring>

namespace Lumen
{

namespace
{

    using namespace RHI;

    /**
     * INFO: Locks the whole clear -> copy -> map round trip with pixel assertions: an empty
     *       readback (all zeros) must fail here instead of passing silently upstream.
     */

    LUMEN_TEST( OpenGLReadback, ClearColorRoundTripsThroughCopyAndMap )
    {
        const TExpected<TSharedRef<IRHIDevice>, FRHIError> Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice();
        LUMEN_CHECK_TRUE( Device.HasValue() );

        const TExpected<TSharedRef<IRHITexture>, FRHIError> Color =
            ( *Device )->CreateTexture( { .Extent         = { 16U, 16U, 1U },
                                          .Format         = ERHIFormat::RGBA8Unorm,
                                          .Usage          = ERHIResourceUsage::RenderTarget | ERHIResourceUsage::CopySource,
                                          .OptimizedClear = {} } );
        LUMEN_CHECK_TRUE( Color.HasValue() );
        FRHITextureViewDesc ViewDesc;
        ViewDesc.Texture                                             = *Color;
        const TExpected<TSharedRef<IRHITextureView>, FRHIError> View = ( *Device )->CreateTextureView( ViewDesc );
        LUMEN_CHECK_TRUE( View.HasValue() );

        const TExpected<TSharedRef<IRHIReadbackAllocator>, FRHIError> ReadbackAllocator =
            ( *Device )->CreateReadbackAllocator( 16ULL * 16ULL * 4ULL );
        LUMEN_CHECK_TRUE( ReadbackAllocator.HasValue() );
        const TExpected<FRHIAllocation, FRHIError> Allocation =
            ( *ReadbackAllocator )->Allocate( { .Size = 1024ULL, .Alignment = 16ULL, .MemoryClass = ERHIMemoryClass::Readback } );
        LUMEN_CHECK_TRUE( Allocation.HasValue() );
        const TExpected<TSharedRef<IRHIBuffer>, FRHIError> Buffer = ( *ReadbackAllocator )->GetBuffer( *Allocation );
        LUMEN_CHECK_TRUE( Buffer.HasValue() );

        TSharedRef<IRHICommandAllocator> Allocator = *( *Device )->CreateCommandAllocator( ERHIQueueType::Graphics );
        TSharedRef<IRHICommandList> List           = *( *Device )->CreateCommandList( Allocator );
        LUMEN_CHECK_TRUE( List->Begin().HasValue() );

        FRHIRenderingDesc Rendering;
        Rendering.Area = { 0, 0, 16U, 16U };
        FRHIRenderingAttachment Attachment;
        Attachment.View       = *View;
        Attachment.LoadOp     = ERHIRenderingLoadOp::Clear;
        Attachment.ClearValue = FRHIColorClearValue{ .Color = { 1.0F, 0.25F, 0.5F, 1.0F } };
        Rendering.ColorAttachments.push_back( Attachment );
        LUMEN_CHECK_TRUE( List->BeginRendering( Rendering ).HasValue() );
        LUMEN_CHECK_TRUE( List->EndRendering().HasValue() );

        const FRHIBufferTextureCopy CopyDesc{ .BufferOffset  = 0ULL,
                                              .RowPitch      = 64ULL,
                                              .SlicePitch    = 1024ULL,
                                              .TextureOffset = {},
                                              .Extent        = { 16U, 16U, 1U },
                                              .Mip           = 0U,
                                              .Layer         = 0U,
                                              .Aspect        = ERHIFormatAspect::Color };
        LUMEN_CHECK_TRUE( List->CopyTextureToBuffer( *Color, *Buffer, CopyDesc ).HasValue() );
        LUMEN_CHECK_TRUE( List->End().HasValue() );

        TSharedRef<IRHIQueue> Queue = *( *Device )->GetQueue( ERHIQueueType::Graphics, 0U );
        FRHISubmitDesc Submit;
        Submit.CommandLists = { List };
        Submit.Completion   = { 1ULL };
        LUMEN_CHECK_TRUE( Queue->Submit( Submit ).HasValue() );
        LUMEN_CHECK_TRUE( Queue->Wait( Submit.Completion, 5.0 ).HasValue() );

        const TExpected<FRHIReadbackAllocation, FRHIError> Mapped = ( *ReadbackAllocator )->Map( *Allocation );
        LUMEN_CHECK_TRUE( Mapped.HasValue() );
        const TSpan<const Byte> Data = Mapped->MappedData;
        LUMEN_CHECK_EQ( Data.size(), 1024ULL );

        const USize CenterPixel = ( 8ULL * 16ULL + 8ULL ) * 4ULL;
        LUMEN_CHECK_EQ( static_cast<Int32>( Data[CenterPixel] ), 255 );
        LUMEN_CHECK_EQ( static_cast<Int32>( Data[CenterPixel + 1ULL] ), 64 );
        LUMEN_CHECK_EQ( static_cast<Int32>( Data[CenterPixel + 2ULL] ), 128 );
        LUMEN_CHECK_EQ( static_cast<Int32>( Data[CenterPixel + 3ULL] ), 255 );
    }

    /**
     * INFO: Authored rasterizer culling must reach GL state at replay: the same CCW triangle
     *       draws under Back, disappears under Front, and reappears under None; flipping the
     *       winding (the 180-degree case) culls it under Back. Pixels are read back, so the
     *       whole chain (desc -> payload -> executor state) is what is being proven.
     */

    LUMEN_TEST( OpenGLCullMode, AuthoredCullingChangesRasterization )
    {
        const TExpected<TSharedRef<IRHIDevice>, FRHIError> Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice();
        LUMEN_CHECK_TRUE( Device.HasValue() );
        if ( not Device )
        {
            return;
        }

        const auto MakeSourceBytes = [] ( const FStringView InSource ) noexcept
        {
            return TVector<Byte>( reinterpret_cast<const Byte *>( InSource.data() ),
                                  reinterpret_cast<const Byte *>( InSource.data() + InSource.size() ) );
        };
        const auto MakeShader = [&Device, &MakeSourceBytes] ( const ERHIShaderStage InStage, const FStringView InSource )
        {
            const TVector<Byte> SourceBytes = MakeSourceBytes( InSource );
            FRHIShaderDesc Desc;
            Desc.Bytecode                                             = SourceBytes;
            Desc.Stage                                                = InStage;
            Desc.EntryPoint                                           = "main";
            Desc.Format                                               = ERHIShaderFormat::Source;
            const TExpected<TSharedRef<IRHIShader>, FRHIError> Shader = ( *Device )->CreateShader( Desc );
            LUMEN_CHECK_TRUE( Shader.HasValue() );
            return *Shader;
        };

        const TSharedRef<IRHIShader> VertexShader =
            MakeShader( ERHIShaderStage::Vertex, "#version 460 core\nlayout(location = 0) in vec3 inPosition;\nvoid main() { "
                                                 "gl_Position = vec4( inPosition, 1.0 ); }\n" );
        const TSharedRef<IRHIShader> PixelShader =
            MakeShader( ERHIShaderStage::Pixel, "#version 460 core\nlayout(location = 0) out vec4 outColor;\nvoid main() { "
                                                "outColor = vec4( 1.0, 0.0, 0.0, 1.0 ); }\n" );
        const TExpected<TSharedRef<IRHIPipelineLayout>, FRHIError> Layout = ( *Device )->CreatePipelineLayout( {} );
        LUMEN_CHECK_TRUE( Layout.HasValue() );

        const auto MakeCullPipeline = [&Device, &VertexShader, &PixelShader, &Layout] ( const ERHICullMode InCull )
        {
            FRHIGraphicsPipelineDesc Desc;
            Desc.VertexShader         = VertexShader;
            Desc.PixelShader          = PixelShader;
            Desc.Layout               = *Layout;
            Desc.ColorFormats         = { ERHIFormat::RGBA8Unorm };
            Desc.Rasterizer.Cull      = InCull;
            Desc.Rasterizer.FrontFace = ERHIFrontFace::CounterClockwise;
            Desc.VertexLayout.Buffers.push_back( { .Slot = 0U, .Stride = 12U, .Rate = ERHIVertexInputRate::Vertex } );
            Desc.VertexLayout.Attributes.push_back(
                { .Location = 0U, .BufferSlot = 0U, .Format = ERHIFormat::RGB32Float, .Offset = 0U } );
            const TExpected<TSharedRef<IRHIPipeline>, FRHIError> Pipeline = ( *Device )->CreateGraphicsPipeline( Desc );
            LUMEN_CHECK_TRUE( Pipeline.HasValue() );
            return *Pipeline;
        };

        const Float32 Positions[]              = { -0.8F, -0.8F, 0.0F, 0.8F, -0.8F, 0.0F, 0.0F, 0.8F, 0.0F };
        const UInt32 CounterClockwiseIndices[] = { 0U, 1U, 2U };
        const UInt32 ClockwiseIndices[]        = { 0U, 2U, 1U };

        const TExpected<TSharedRef<IRHIBuffer>, FRHIError> VertexBuffer =
            ( *Device )->CreateBuffer( { .Size         = static_cast<UInt64>( sizeof( Positions ) ),
                                         .Usage        = ERHIResourceUsage::VertexBuffer | ERHIResourceUsage::CopyDestination,
                                         .MemoryClass  = ERHIMemoryClass::DeviceLocal,
                                         .InitialState = ERHIResourceState::Common } );
        const TExpected<TSharedRef<IRHIBuffer>, FRHIError> CounterClockwiseBuffer =
            ( *Device )->CreateBuffer( { .Size         = static_cast<UInt64>( sizeof( CounterClockwiseIndices ) ),
                                         .Usage        = ERHIResourceUsage::IndexBuffer | ERHIResourceUsage::CopyDestination,
                                         .MemoryClass  = ERHIMemoryClass::DeviceLocal,
                                         .InitialState = ERHIResourceState::Common } );
        const TExpected<TSharedRef<IRHIBuffer>, FRHIError> ClockwiseBuffer =
            ( *Device )->CreateBuffer( { .Size         = static_cast<UInt64>( sizeof( ClockwiseIndices ) ),
                                         .Usage        = ERHIResourceUsage::IndexBuffer | ERHIResourceUsage::CopyDestination,
                                         .MemoryClass  = ERHIMemoryClass::DeviceLocal,
                                         .InitialState = ERHIResourceState::Common } );
        LUMEN_CHECK_TRUE( VertexBuffer.HasValue() );
        LUMEN_CHECK_TRUE( CounterClockwiseBuffer.HasValue() );
        LUMEN_CHECK_TRUE( ClockwiseBuffer.HasValue() );

        TSharedRef<IRHIQueue> Queue = *( *Device )->GetQueue( ERHIQueueType::Graphics, 0U );

        const auto SubmitAndWait = [&Queue] ( const TSharedRef<IRHICommandList> &InList )
        {
            FRHISubmitDesc Submit;
            Submit.CommandLists = { InList };
            Submit.Completion   = { Queue->GetCompletedValue().Value + 1ULL };
            LUMEN_CHECK_TRUE( Queue->Submit( Submit ).HasValue() );
            LUMEN_CHECK_TRUE( Queue->Wait( Submit.Completion, 5.0 ).HasValue() );
        };

        {
            const UInt64 TotalBytes = static_cast<UInt64>( sizeof( Positions ) + 2U * sizeof( CounterClockwiseIndices ) );
            const TExpected<TSharedRef<IRHIUploadAllocator>, FRHIError> UploadAllocator =
                ( *Device )->CreateUploadAllocator( TotalBytes );
            LUMEN_CHECK_TRUE( UploadAllocator.HasValue() );
            const TExpected<FRHIUploadAllocation, FRHIError> Staging =
                ( *UploadAllocator )
                    ->Allocate( { .Size = TotalBytes, .Alignment = 16ULL, .MemoryClass = ERHIMemoryClass::Upload } );
            LUMEN_CHECK_TRUE( Staging.HasValue() );

            Byte *Base = Staging->MappedData.data();
            std::memcpy( Base, Positions, sizeof( Positions ) );
            std::memcpy( Base + sizeof( Positions ), CounterClockwiseIndices, sizeof( CounterClockwiseIndices ) );
            std::memcpy( Base + sizeof( Positions ) + sizeof( CounterClockwiseIndices ), ClockwiseIndices,
                         sizeof( ClockwiseIndices ) );

            TSharedRef<IRHICommandAllocator> Allocator = *( *Device )->CreateCommandAllocator( ERHIQueueType::Graphics );
            TSharedRef<IRHICommandList> List           = *( *Device )->CreateCommandList( Allocator );
            LUMEN_CHECK_TRUE( List->Begin().HasValue() );
            LUMEN_CHECK_TRUE(
                List->CopyBuffer( Staging->Buffer, *VertexBuffer, { .Size = static_cast<UInt64>( sizeof( Positions ) ) } )
                    .HasValue() );
            LUMEN_CHECK_TRUE( List->CopyBuffer( Staging->Buffer, *CounterClockwiseBuffer,
                                                { .SourceOffset = static_cast<UInt64>( sizeof( Positions ) ),
                                                  .Size         = static_cast<UInt64>( sizeof( CounterClockwiseIndices ) ) } )
                                  .HasValue() );
            LUMEN_CHECK_TRUE( List->CopyBuffer( Staging->Buffer, *ClockwiseBuffer,
                                                { .SourceOffset = static_cast<UInt64>( sizeof( Positions ) +
                                                                                       sizeof( CounterClockwiseIndices ) ),
                                                  .Size         = static_cast<UInt64>( sizeof( ClockwiseIndices ) ) } )
                                  .HasValue() );
            LUMEN_CHECK_TRUE( List->End().HasValue() );
            SubmitAndWait( List );
        }

        const TExpected<TSharedRef<IRHITexture>, FRHIError> Color =
            ( *Device )->CreateTexture( { .Extent         = { 16U, 16U, 1U },
                                          .Format         = ERHIFormat::RGBA8Unorm,
                                          .Usage          = ERHIResourceUsage::RenderTarget | ERHIResourceUsage::CopySource,
                                          .OptimizedClear = {} } );
        LUMEN_CHECK_TRUE( Color.HasValue() );
        FRHITextureViewDesc ViewDesc;
        ViewDesc.Texture                                             = *Color;
        const TExpected<TSharedRef<IRHITextureView>, FRHIError> View = ( *Device )->CreateTextureView( ViewDesc );
        LUMEN_CHECK_TRUE( View.HasValue() );

        const TExpected<TSharedRef<IRHIReadbackAllocator>, FRHIError> ReadbackAllocator =
            ( *Device )->CreateReadbackAllocator( 16ULL * 16ULL * 4ULL );
        LUMEN_CHECK_TRUE( ReadbackAllocator.HasValue() );
        const TExpected<FRHIAllocation, FRHIError> Allocation =
            ( *ReadbackAllocator )->Allocate( { .Size = 1024ULL, .Alignment = 16ULL, .MemoryClass = ERHIMemoryClass::Readback } );
        LUMEN_CHECK_TRUE( Allocation.HasValue() );
        const TExpected<TSharedRef<IRHIBuffer>, FRHIError> ReadbackBuffer = ( *ReadbackAllocator )->GetBuffer( *Allocation );
        LUMEN_CHECK_TRUE( ReadbackBuffer.HasValue() );

        struct FCullCase final
        {
            ERHICullMode Cull;
            Bool bClockwise;
            Bool bExpectDrawn;
        };
        const FCullCase Cases[] = {
            { ERHICullMode::Back, false, true },
            { ERHICullMode::Back, true, false },
            { ERHICullMode::Front, false, false },
            { ERHICullMode::None, true, true },
        };
        const USize CenterPixel = ( 8ULL * 16ULL + 8ULL ) * 4ULL;

        for ( const FCullCase &Case : Cases )
        {
            const TSharedRef<IRHIPipeline> Pipeline    = MakeCullPipeline( Case.Cull );
            TSharedRef<IRHICommandAllocator> Allocator = *( *Device )->CreateCommandAllocator( ERHIQueueType::Graphics );
            TSharedRef<IRHICommandList> List           = *( *Device )->CreateCommandList( Allocator );
            LUMEN_CHECK_TRUE( List->Begin().HasValue() );

            FRHIRenderingDesc Rendering;
            Rendering.Area = { 0, 0, 16U, 16U };
            FRHIRenderingAttachment Attachment;
            Attachment.View       = *View;
            Attachment.LoadOp     = ERHIRenderingLoadOp::Clear;
            Attachment.ClearValue = FRHIColorClearValue{ .Color = { 0.0F, 0.0F, 0.0F, 1.0F } };
            Rendering.ColorAttachments.push_back( Attachment );
            LUMEN_CHECK_TRUE( List->BeginRendering( Rendering ).HasValue() );
            LUMEN_CHECK_TRUE( List->SetPipeline( Pipeline ).HasValue() );
            LUMEN_CHECK_TRUE( List->SetVertexBuffer( 0U, *VertexBuffer, 0ULL ).HasValue() );
            LUMEN_CHECK_TRUE( List->SetIndexBuffer( Case.bClockwise ? *ClockwiseBuffer : *CounterClockwiseBuffer, 0ULL,
                                                    ERHIIndexFormat::Index32 )
                                  .HasValue() );
            LUMEN_CHECK_TRUE( List->DrawIndexed( { .IndexCount = 3U } ).HasValue() );
            LUMEN_CHECK_TRUE( List->EndRendering().HasValue() );

            const FRHIBufferTextureCopy CopyDesc{ .BufferOffset  = 0ULL,
                                                  .RowPitch      = 64ULL,
                                                  .SlicePitch    = 1024ULL,
                                                  .TextureOffset = {},
                                                  .Extent        = { 16U, 16U, 1U },
                                                  .Mip           = 0U,
                                                  .Layer         = 0U,
                                                  .Aspect        = ERHIFormatAspect::Color };
            LUMEN_CHECK_TRUE( List->CopyTextureToBuffer( *Color, *ReadbackBuffer, CopyDesc ).HasValue() );
            LUMEN_CHECK_TRUE( List->End().HasValue() );
            SubmitAndWait( List );

            const TExpected<FRHIReadbackAllocation, FRHIError> Mapped = ( *ReadbackAllocator )->Map( *Allocation );
            LUMEN_CHECK_TRUE( Mapped.HasValue() );
            const Int32 CenterRed = static_cast<Int32>( Mapped->MappedData[CenterPixel] );
            LUMEN_CHECK_EQ( CenterRed, Case.bExpectDrawn ? 255 : 0 );
        }
    }

} // namespace

} // namespace Lumen

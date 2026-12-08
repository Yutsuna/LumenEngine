/**
 * @file OpenGLReadbackTests.cpp
 * @brief Functional coverage of the texture-to-readback copy path on a real GL device.
 */

#include "Device/RHIConformanceDeviceFactory.hpp"

#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Memory/IRHIReadbackAllocator.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Resources/IRHIBuffer.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <Tests/UnitTest.hpp>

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

} // namespace

} // namespace Lumen

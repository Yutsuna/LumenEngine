/**
 * @file OpenGLSwapchainBridgeTests.cpp
 * @brief Functional coverage for windowed presentation through IRHISurfaceBridge.
 */

#include "Device/RHIConformanceDeviceFactory.hpp"

#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Memory/IRHIReadbackAllocator.hpp>
#include <RHI/Presentation/IRHISurfaceBridge.hpp>
#include <RHI/Presentation/IRHISwapchain.hpp>
#include <RHI/Presentation/RHIAcquiredImage.hpp>
#include <RHI/Presentation/RHISwapchainDesc.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <RHI/Resources/RHITextureViewDesc.hpp>

#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    using namespace RHI;

    class FRecordingSurfaceBridge final : public IRHISurfaceBridge
    {
    public:

        [[nodiscard]] TExpected<FRHINativeSurface, FRHIError> CreateNativeSurface ( const UPtr InBackendHandle ) noexcept override
        {
            ++CreateCount;
            return FRHINativeSurface{ .BackendHandle = InBackendHandle, .SurfaceHandle = 1U, .ContextHandle = 2U };
        }
        void DestroyNativeSurface ( const FRHINativeSurface & ) noexcept override
        {
            ++DestroyCount;
        }
        [[nodiscard]] FRHIExpected MakeCurrent ( const FRHINativeSurface & ) noexcept override
        {
            ++MakeCurrentCount;
            return {};
        }
        [[nodiscard]] FRHIExpected Present ( const FRHINativeSurface &, const Int32 InSwapInterval ) noexcept override
        {
            ++PresentCount;
            LastSwapInterval = InSwapInterval;
            return {};
        }
        [[nodiscard]] TExpected<FRHIExtent3D, FRHIError> GetExtent () const noexcept override
        {
            return FRHIExtent3D{ 320U, 200U, 1U };
        }
        [[nodiscard]] TOptional<UPtr> ResolveProcedure ( const FStringView ) noexcept override
        {
            return {};
        }

        UInt32 CreateCount      = 0U;
        UInt32 DestroyCount     = 0U;
        UInt32 MakeCurrentCount = 0U;
        UInt32 PresentCount     = 0U;
        Int32 LastSwapInterval  = -1;
    };

    [[nodiscard]] FRHISwapchainDesc MakeWindowDesc ( const TSharedPtr<FRecordingSurfaceBridge> &InBridge,
                                                     const ERHIPresentMode InMode ) noexcept
    {
        FRHISwapchainDesc Desc;
        Desc.Surface.Type          = ERHISurfaceType::Window;
        Desc.Surface.NativeWindow  = 7U;
        Desc.Surface.Bridge        = StaticCastSharedPtr<IRHISurfaceBridge>( InBridge );
        Desc.Surface.InitialExtent = { 320U, 200U, 1U };
        Desc.Extent                = Desc.Surface.InitialExtent;
        Desc.ImageCount            = 2U;
        Desc.PresentMode           = InMode;
        return Desc;
    }

    LUMEN_TEST( OpenGLSwapchainBridge, WindowFifoAndImmediatePresentThroughBridge )
    {
        const TExpected<TSharedRef<IRHIDevice>, FRHIError> Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice();
        LUMEN_CHECK_TRUE( Device.HasValue() );
        TSharedRef<IRHIQueue> Queue = *( *Device )->GetQueue( ERHIQueueType::Graphics, 0U );

        for ( const ERHIPresentMode Mode : { ERHIPresentMode::Fifo, ERHIPresentMode::Immediate } )
        {
            TSharedPtr<FRecordingSurfaceBridge> Bridge = MakeShared<FRecordingSurfaceBridge>();
            const TExpected<TSharedRef<IRHISwapchain>, FRHIError> Swapchain =
                ( *Device )->CreateSwapchain( MakeWindowDesc( Bridge, Mode ) );
            LUMEN_CHECK_TRUE( Swapchain.HasValue() );
            LUMEN_CHECK_EQ( Bridge->CreateCount, 1U );
            LUMEN_CHECK_TRUE( ( *Swapchain )->GetImageCount() >= 2U );

            const TExpected<FRHIAcquiredImage, FRHIError> Image = ( *Swapchain )->AcquireNextImage();
            LUMEN_CHECK_TRUE( Image.HasValue() );
            LUMEN_CHECK_TRUE( ( *Swapchain )->Present( *Queue, *Image, nullptr ).HasValue() );
            LUMEN_CHECK_EQ( Bridge->PresentCount, 1U );
            LUMEN_CHECK_EQ( Bridge->LastSwapInterval, Mode == ERHIPresentMode::Fifo ? 1 : 0 );
        }
    }

    LUMEN_TEST( OpenGLSwapchainBridge, ResizeRequiresReleasedImageAndMailboxIsRejected )
    {
        const TExpected<TSharedRef<IRHIDevice>, FRHIError> Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice();
        LUMEN_CHECK_TRUE( Device.HasValue() );
        TSharedRef<IRHIQueue> Queue = *( *Device )->GetQueue( ERHIQueueType::Graphics, 0U );

        TSharedPtr<FRecordingSurfaceBridge> Bridge = MakeShared<FRecordingSurfaceBridge>();
        const TExpected<TSharedRef<IRHISwapchain>, FRHIError> Swapchain =
            ( *Device )->CreateSwapchain( MakeWindowDesc( Bridge, ERHIPresentMode::Fifo ) );
        LUMEN_CHECK_TRUE( Swapchain.HasValue() );

        const TExpected<FRHIAcquiredImage, FRHIError> Image = ( *Swapchain )->AcquireNextImage();
        LUMEN_CHECK_TRUE( Image.HasValue() );
        LUMEN_CHECK_HAS_ERROR( ( *Swapchain )->Resize( { 640U, 480U, 1U } ) );
        LUMEN_CHECK_TRUE( ( *Swapchain )->Present( *Queue, *Image, nullptr ).HasValue() );
        LUMEN_CHECK_TRUE( ( *Swapchain )->Resize( { 640U, 480U, 1U } ).HasValue() );
        LUMEN_CHECK_TRUE( ( *Swapchain )->GetImageCount() >= 2U );

        const TExpected<TSharedRef<IRHISwapchain>, FRHIError> Mailbox =
            ( *Device )->CreateSwapchain( MakeWindowDesc( Bridge, ERHIPresentMode::Mailbox ) );
        LUMEN_CHECK_HAS_ERROR( Mailbox );
        LUMEN_CHECK_EQ( Mailbox.Error().Code, ERHIErrorCode::Unsupported );
    }

    /**
     * INFO: Regression for recycled GL texture names across swapchain rebuilds: returning to a previously
     *       used size must still render into the NEW acquired images. A framebuffer cache keyed by texture
     *       name alone can hit an FBO attached to a deleted generation's texture, silently leaving the
     *       presented image black (clear color never lands) with no error anywhere.
     */
    LUMEN_TEST( OpenGLSwapchainBridge, ResizeBackToRecycledSizeStillRendersIntoAcquiredImage )
    {
        const TExpected<TSharedRef<IRHIDevice>, FRHIError> Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice();
        LUMEN_CHECK_TRUE( Device.HasValue() );
        if ( not Device )
        {
            return;
        }
        TSharedRef<IRHIQueue> Queue = *( *Device )->GetQueue( ERHIQueueType::Graphics, 0U );

        TSharedPtr<FRecordingSurfaceBridge> Bridge = MakeShared<FRecordingSurfaceBridge>();
        FRHISwapchainDesc Desc;
        Desc.Surface.Type          = ERHISurfaceType::Window;
        Desc.Surface.NativeWindow  = 7U;
        Desc.Surface.Bridge        = StaticCastSharedPtr<IRHISurfaceBridge>( Bridge );
        Desc.Surface.InitialExtent = { 16U, 16U, 1U };
        Desc.Extent                = Desc.Surface.InitialExtent;
        Desc.ImageCount            = 2U;
        Desc.ImageUsage            = ERHIResourceUsage::RenderTarget | ERHIResourceUsage::CopySource;
        const TExpected<TSharedRef<IRHISwapchain>, FRHIError> Swapchain = ( *Device )->CreateSwapchain( Desc );
        LUMEN_CHECK_TRUE( Swapchain.HasValue() );
        if ( not Swapchain )
        {
            return;
        }

        const TExpected<TSharedRef<IRHIReadbackAllocator>, FRHIError> ReadbackAllocator =
            ( *Device )->CreateReadbackAllocator( 32ULL * 32ULL * 4ULL );
        LUMEN_CHECK_TRUE( ReadbackAllocator.HasValue() );
        const TExpected<FRHIAllocation, FRHIError> Allocation =
            ( *ReadbackAllocator )
                ->Allocate( { .Size = 32ULL * 32ULL * 4ULL, .Alignment = 16ULL, .MemoryClass = ERHIMemoryClass::Readback } );
        LUMEN_CHECK_TRUE( Allocation.HasValue() );
        const TExpected<TSharedRef<IRHIBuffer>, FRHIError> Buffer = ( *ReadbackAllocator )->GetBuffer( *Allocation );
        LUMEN_CHECK_TRUE( Buffer.HasValue() );

        struct FClearCase
        {
            FRHIExtent3D Extent;
            FRHIColorClearValue Clear;
            Byte ExpectedR;
            Byte ExpectedG;
            Byte ExpectedB;
        };
        const FClearCase Cases[] = {
            { { 16U, 16U, 1U }, { .Color = { 1.0F, 0.0F, 0.0F, 1.0F } }, 255U, 0U, 0U },
            { { 32U, 32U, 1U }, { .Color = { 0.0F, 1.0F, 0.0F, 1.0F } }, 0U, 255U, 0U },
            { { 16U, 16U, 1U }, { .Color = { 0.0F, 0.0F, 1.0F, 1.0F } }, 0U, 0U, 255U },
            { { 32U, 32U, 1U }, { .Color = { 1.0F, 0.0F, 0.0F, 1.0F } }, 255U, 0U, 0U },
            { { 16U, 16U, 1U }, { .Color = { 0.0F, 1.0F, 0.0F, 1.0F } }, 0U, 255U, 0U },
        };

        UInt64 CompletionValue = 0ULL;
        for ( USize CaseIndex = 0ULL; CaseIndex < sizeof( Cases ) / sizeof( Cases[0] ); ++CaseIndex )
        {
            const FClearCase &Case                                 = Cases[CaseIndex];
            const TExpected<FRHIAcquiredImage, FRHIError> Acquired = ( *Swapchain )->AcquireNextImage();
            LUMEN_CHECK_TRUE( Acquired.HasValue() );
            if ( not Acquired )
            {
                return;
            }

            FRHITextureViewDesc ViewDesc;
            ViewDesc.Texture                                             = Acquired->Image;
            const TExpected<TSharedRef<IRHITextureView>, FRHIError> View = ( *Device )->CreateTextureView( ViewDesc );
            LUMEN_CHECK_TRUE( View.HasValue() );

            TSharedRef<IRHICommandAllocator> Allocator = *( *Device )->CreateCommandAllocator( ERHIQueueType::Graphics );
            TSharedRef<IRHICommandList> List           = *( *Device )->CreateCommandList( Allocator );
            LUMEN_CHECK_TRUE( List->Begin().HasValue() );
            FRHIRenderingDesc Rendering;
            Rendering.Area = { 0, 0, Case.Extent.Width, Case.Extent.Height };
            FRHIRenderingAttachment Attachment;
            Attachment.View       = *View;
            Attachment.LoadOp     = ERHIRenderingLoadOp::Clear;
            Attachment.ClearValue = Case.Clear;
            Rendering.ColorAttachments.push_back( Attachment );
            LUMEN_CHECK_TRUE( List->BeginRendering( Rendering ).HasValue() );
            LUMEN_CHECK_TRUE( List->EndRendering().HasValue() );
            const FRHIBufferTextureCopy CopyDesc{ .BufferOffset = 0ULL,
                                                  .RowPitch     = static_cast<UInt64>( Case.Extent.Width ) * 4ULL,
                                                  .SlicePitch =
                                                      static_cast<UInt64>( Case.Extent.Width ) * Case.Extent.Height * 4ULL,
                                                  .TextureOffset = {},
                                                  .Extent        = Case.Extent,
                                                  .Mip           = 0U,
                                                  .Layer         = 0U,
                                                  .Aspect        = ERHIFormatAspect::Color };
            const TExpected<TSharedRef<IRHITexture>, FRHIError> Image = ( *Swapchain )->GetImage( Acquired->ImageIndex );
            LUMEN_CHECK_TRUE( Image.HasValue() );
            LUMEN_CHECK_TRUE( List->CopyTextureToBuffer( *Image, *Buffer, CopyDesc ).HasValue() );
            LUMEN_CHECK_TRUE( List->End().HasValue() );

            FRHISubmitDesc Submit;
            Submit.CommandLists = { List };
            Submit.Completion   = { ++CompletionValue };
            LUMEN_CHECK_TRUE( Queue->Submit( Submit ).HasValue() );
            LUMEN_CHECK_TRUE( Queue->Wait( Submit.Completion, 5.0 ).HasValue() );

            {
                const TExpected<FRHIReadbackAllocation, FRHIError> Mapped = ( *ReadbackAllocator )->Map( *Allocation );
                LUMEN_CHECK_TRUE( Mapped.HasValue() );
                const USize CenterPixel =
                    ( static_cast<USize>( Case.Extent.Height / 2U ) * Case.Extent.Width + Case.Extent.Width / 2U ) * 4ULL;
                LUMEN_CHECK_EQ( static_cast<Int32>( Mapped->MappedData[CenterPixel] ), static_cast<Int32>( Case.ExpectedR ) );
                LUMEN_CHECK_EQ( static_cast<Int32>( Mapped->MappedData[CenterPixel + 1ULL] ),
                                static_cast<Int32>( Case.ExpectedG ) );
                LUMEN_CHECK_EQ( static_cast<Int32>( Mapped->MappedData[CenterPixel + 2ULL] ),
                                static_cast<Int32>( Case.ExpectedB ) );
            }

            LUMEN_CHECK_TRUE( ( *Swapchain )->Present( *Queue, *Acquired, nullptr ).HasValue() );
            if ( CaseIndex + 1ULL < sizeof( Cases ) / sizeof( Cases[0] ) )
            {
                LUMEN_CHECK_TRUE( ( *Swapchain )->Resize( Cases[CaseIndex + 1ULL].Extent ).HasValue() );
            }
        }
    }

} // namespace

} // namespace Lumen

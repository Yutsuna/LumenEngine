/**
 * @file OpenGLRenderFixture.cpp
 * @brief Implements the pixel test fixture of the OpenGL backend.
 */

#include "OpenGLRenderFixture.hpp"

#include "Device/RHIConformanceDeviceFactory.hpp"

#include <Algo/ForEach.hpp>

#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/RHICopyDescs.hpp>
#include <RHI/Memory/IRHIReadbackAllocator.hpp>
#include <RHI/Memory/IRHIUploadAllocator.hpp>
#include <RHI/Queue/RHISubmitDesc.hpp>
#include <RHI/Shaders/RHIShaderDesc.hpp>
#include <RHI/Types/RHIFormatInfo.hpp>

#include <cstring>

namespace Lumen
{

namespace RHIOpenGL
{

    namespace Tests
    {

        FOpenGLRenderFixture::FOpenGLRenderFixture ( const UInt32 InTargetSize )
            : Device( Require( RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice() ) ),
              Queue( *Device->GetQueue( RHI::ERHIQueueType::Graphics, 0U ) ), TargetSize( InTargetSize )
        {
            /* */
        }

        /* */

        RHI::IRHIDevice &FOpenGLRenderFixture::GetDevice () const noexcept
        {
            return *Device;
        }

        /* */

        TSharedRef<RHI::IRHIShader> FOpenGLRenderFixture::MakeShader ( const RHI::ERHIShaderStage InStage,
                                                                       const FStringView InSource ) const
        {
            RHI::FRHIShaderDesc Desc;
            Desc.Bytecode   = AsBytes( TSpan<const AnsiChar>( InSource.data(), InSource.size() ) );
            Desc.Stage      = InStage;
            Desc.EntryPoint = "main";
            Desc.Format     = RHI::ERHIShaderFormat::Source;
            return Require( Device->CreateShader( Desc ) );
        }

        /* */

        FRenderTarget FOpenGLRenderFixture::MakeTarget ( const RHI::ERHIFormat InFormat,
                                                         const RHI::ERHISampleCount InSamples ) const
        {
            using EUsage = RHI::ERHIResourceUsage;
            RHI::FRHITextureDesc Desc;
            Desc.Extent                                = { TargetSize, TargetSize, 1U };
            Desc.Format                                = InFormat;
            Desc.SampleCount                           = InSamples;
            Desc.Usage                                 = RHI::GetRHIFormatInfo( InFormat ).HasColor()
                                                             ? EUsage::RenderTarget | EUsage::ShaderResource | EUsage::CopySource
                                                             : EUsage::DepthStencil;
            const TSharedRef<RHI::IRHITexture> Texture = Require( Device->CreateTexture( Desc ) );

            RHI::FRHITextureViewDesc ViewDesc;
            ViewDesc.Texture = Texture;
            return { .Texture = Texture, .View = Require( Device->CreateTextureView( ViewDesc ) ) };
        }

        /* */

        TSharedRef<RHI::IRHIBuffer> FOpenGLRenderFixture::MakeBuffer ( const TSpan<const Byte> InContents,
                                                                       const RHI::ERHIResourceUsage InUsage ) const
        {
            const TSharedRef<RHI::IRHIBuffer> Buffer             = Require( Device->CreateBuffer(
                { .Size = InContents.size(), .Usage = InUsage | RHI::ERHIResourceUsage::CopyDestination } ) );
            const TSharedRef<RHI::IRHIUploadAllocator> Allocator = Require( Device->CreateUploadAllocator( InContents.size() ) );
            const RHI::FRHIUploadAllocation Staging              = Require( Allocator->Allocate(
                { .Size = InContents.size(), .Alignment = 16ULL, .MemoryClass = RHI::ERHIMemoryClass::Upload } ) );
            std::memcpy( Staging.MappedData.data(), InContents.data(), InContents.size() );

            Submit( [&] ( RHI::IRHICommandList &InList )
            {
                LUMEN_CHECK_HAS_VALUE( InList.CopyBuffer( Staging.Buffer, Buffer, { .Size = InContents.size() } ) );
            } );
            return Buffer;
        }

        /* */

        RHI::FRHIRenderingDesc FOpenGLRenderFixture::MakeRendering ( const TSpan<const FRenderTarget> InColors,
                                                                     const RHI::FRHIColorClearValue *const InClear ) const
        {
            RHI::FRHIRenderingDesc Rendering;
            Rendering.Area = { 0, 0, TargetSize, TargetSize };
            Algo::ForEach( InColors, [&Rendering, InClear] ( const FRenderTarget &InColor )
            {
                RHI::FRHIRenderingAttachment Attachment;
                Attachment.View = InColor.View;
                if ( InClear != nullptr )
                {
                    Attachment.LoadOp     = RHI::ERHIRenderingLoadOp::Clear;
                    Attachment.ClearValue = *InClear;
                }
                Rendering.ColorAttachments.push_back( Attachment );
            } );
            return Rendering;
        }

        /* */

        void FOpenGLRenderFixture::Submit ( const TFunction<void( RHI::IRHICommandList & )> &InRecord ) const
        {
            const TSharedRef<RHI::IRHICommandAllocator> Allocator =
                Require( Device->CreateCommandAllocator( RHI::ERHIQueueType::Graphics ) );
            const TSharedRef<RHI::IRHICommandList> List = Require( Device->CreateCommandList( Allocator ) );
            LUMEN_CHECK_HAS_VALUE( List->Begin() );
            InRecord( *List );
            LUMEN_CHECK_HAS_VALUE( List->End() );

            RHI::FRHISubmitDesc Desc;
            Desc.CommandLists = { List };
            Desc.Completion   = { Queue->GetCompletedValue().Value + 1ULL };
            LUMEN_CHECK_HAS_VALUE( Queue->Submit( Desc ) );
            LUMEN_CHECK_HAS_VALUE( Queue->Wait( Desc.Completion, 5.0 ) );
        }

        /* */

        TVector<Byte> FOpenGLRenderFixture::Read ( const FRenderTarget &InTarget ) const
        {
            const UInt64 RowPitch = 4ULL * TargetSize;
            const UInt64 Size     = RowPitch * TargetSize;
            return ReadBack( Size, [&] ( RHI::IRHICommandList &InList, const TSharedRef<RHI::IRHIBuffer> &InDestination )
            {
                LUMEN_CHECK_HAS_VALUE( InList.CopyTextureToBuffer( InTarget.Texture, InDestination,
                                                                   { .BufferOffset  = 0ULL,
                                                                     .RowPitch      = RowPitch,
                                                                     .SlicePitch    = Size,
                                                                     .TextureOffset = {},
                                                                     .Extent        = { TargetSize, TargetSize, 1U },
                                                                     .Mip           = 0U,
                                                                     .Layer         = 0U,
                                                                     .Aspect        = RHI::ERHIFormatAspect::Color } ) );
            } );
        }

        /* */

        TVector<Byte> FOpenGLRenderFixture::Read ( const TSharedRef<RHI::IRHIBuffer> &InBuffer, const UInt64 InSize ) const
        {
            return ReadBack( InSize, [&] ( RHI::IRHICommandList &InList, const TSharedRef<RHI::IRHIBuffer> &InDestination )
            {
                LUMEN_CHECK_HAS_VALUE( InList.CopyBuffer( InBuffer, InDestination, { .Size = InSize } ) );
            } );
        }

        /* */

        TVector<Byte> FOpenGLRenderFixture::ReadBack (
            const UInt64 InSize,
            const TFunction<void( RHI::IRHICommandList &, const TSharedRef<RHI::IRHIBuffer> & )> &InRecordCopy ) const
        {
            const TSharedRef<RHI::IRHIReadbackAllocator> Allocator = Require( Device->CreateReadbackAllocator( InSize ) );
            const RHI::FRHIAllocation Staging                      = Require(
                Allocator->Allocate( { .Size = InSize, .Alignment = 16ULL, .MemoryClass = RHI::ERHIMemoryClass::Readback } ) );
            const TSharedRef<RHI::IRHIBuffer> Buffer = Require( Allocator->GetBuffer( Staging ) );
            Submit( [&] ( RHI::IRHICommandList &InList )
            {
                InRecordCopy( InList, Buffer );
            } );
            const RHI::FRHIReadbackAllocation Mapped = Require( Allocator->Map( Staging ) );
            return { Mapped.MappedData.begin(), Mapped.MappedData.end() };
        }

    } // namespace Tests

} // namespace RHIOpenGL

} // namespace Lumen

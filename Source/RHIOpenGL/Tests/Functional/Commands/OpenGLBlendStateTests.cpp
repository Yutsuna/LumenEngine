/**
 * @file OpenGLBlendStateTests.cpp
 * @brief The blending and write mask authored in a pipeline, read back from a real GL device.
 */

#include "Device/RHIConformanceDeviceFactory.hpp"

#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHICopyDescs.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Memory/IRHIReadbackAllocator.hpp>
#include <RHI/Memory/RHIMemoryClass.hpp>
#include <RHI/Pipelines/IRHIPipeline.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPipelineLayoutDesc.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Queue/RHISubmitDesc.hpp>
#include <RHI/Resources/IRHIBuffer.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <RHI/Resources/RHIResourceUsage.hpp>
#include <RHI/Shaders/IRHIShader.hpp>
#include <RHI/Shaders/RHIShaderDesc.hpp>

#include <Templates/Array.hpp>

#include <Tests/UnitTest.hpp>

#include <format>

namespace Lumen
{

namespace
{

    using namespace RHI;

    constexpr UInt32 TargetCount  = 2U;
    constexpr UInt32 TargetSize   = 4U;
    constexpr UInt64 TargetBytes  = 4ULL * TargetSize * TargetSize;
    constexpr UInt32 ChannelCount = 4U;

    /** @brief What every case is drawn over; no channel of it equals the source's, so each state leaves its own mark. */
    constexpr Float32 ClearColor[ChannelCount] = { 1.0F, 0.0F, 0.5F, 1.0F };

    /** @brief A full-screen triangle writing half-covered premultiplied green to both targets. */
    constexpr FStringView VertexSource = R"(#version 460 core
void main ()
{
    gl_Position = vec4( vec2( gl_VertexID & 1, gl_VertexID >> 1 ) * 4.0 - 1.0, 0.0, 1.0 );
}
)";
    constexpr FStringView PixelSource  = R"(#version 460 core
layout( location = 0 ) out vec4 First;
layout( location = 1 ) out vec4 Second;
void main ()
{
    First  = vec4( 0.0, 0.5, 0.0, 0.5 );
    Second = First;
}
)";

    constexpr FRHIBlendAttachmentState Opaque{};
    constexpr FRHIBlendAttachmentState Premultiplied{ .bEnabled         = true,
                                                      .DestinationColor = ERHIBlendFactor::InverseSourceAlpha,
                                                      .DestinationAlpha = ERHIBlendFactor::InverseSourceAlpha };
    constexpr FRHIBlendAttachmentState Additive{
        .bEnabled = true, .DestinationColor = ERHIBlendFactor::One, .DestinationAlpha = ERHIBlendFactor::One };
    constexpr FRHIBlendAttachmentState Subtractive{ .bEnabled         = true,
                                                    .DestinationColor = ERHIBlendFactor::One,
                                                    .ColorOp          = ERHIBlendOp::ReverseSubtract,
                                                    .DestinationAlpha = ERHIBlendFactor::One,
                                                    .AlphaOp          = ERHIBlendOp::ReverseSubtract };
    constexpr FRHIBlendAttachmentState Darkest{ .bEnabled = true, .ColorOp = ERHIBlendOp::Min, .AlphaOp = ERHIBlendOp::Min };
    constexpr FRHIBlendAttachmentState RedAndBlueOnly{ .WriteMask = 0b0101U };

    /** @brief The states of the two targets and the color each must end with. */
    struct FBlendCase final
    {
        FStringView Name;
        FRHIBlendAttachmentState Blends[TargetCount];
        Int32 Expected[TargetCount][ChannelCount];
    };

    /** @brief The targets, shaders and staging memory shared by every case. */
    class FBlendFixture final
    {
    public:

        explicit FBlendFixture ( IRHIDevice &InDevice )
            : Device( InDevice ), Queue( *InDevice.GetQueue( ERHIQueueType::Graphics, 0U ) ),
              VertexShader( MakeShader( ERHIShaderStage::Vertex, VertexSource ) ),
              PixelShader( MakeShader( ERHIShaderStage::Pixel, PixelSource ) ), Layout( *InDevice.CreatePipelineLayout( {} ) ),
              Readback( *InDevice.CreateReadbackAllocator( TargetCount * TargetBytes ) ),
              Staging( *Readback->Allocate(
                  { .Size = TargetCount * TargetBytes, .Alignment = 16ULL, .MemoryClass = ERHIMemoryClass::Readback } ) )
        {
            for ( UInt32 Target = 0U; Target < TargetCount; ++Target )
            {
                Textures.push_back(
                    *Device.CreateTexture( { .Extent         = { TargetSize, TargetSize, 1U },
                                             .Format         = ERHIFormat::RGBA8Unorm,
                                             .Usage          = ERHIResourceUsage::RenderTarget | ERHIResourceUsage::CopySource,
                                             .OptimizedClear = {} } ) );
                FRHITextureViewDesc ViewDesc;
                ViewDesc.Texture = Textures.back();
                Views.push_back( *Device.CreateTextureView( ViewDesc ) );
            }
        }

        /** @brief Clears both targets, draws over them with InBlends and checks the first pixel of each. */
        void Check ( const FBlendCase &InCase, const Bool bInPipelineFirst )
        {
            FRHIGraphicsPipelineDesc Desc;
            Desc.VertexShader = VertexShader;
            Desc.PixelShader  = PixelShader;
            Desc.Layout       = Layout;
            Desc.ColorFormats.assign( TargetCount, ERHIFormat::RGBA8Unorm );
            Desc.Blend.Attachments.assign( InCase.Blends, InCase.Blends + TargetCount );
            const TSharedRef<IRHIPipeline> Pipeline = *Device.CreateGraphicsPipeline( Desc );

            FRHIRenderingDesc Rendering;
            Rendering.Area = { 0, 0, TargetSize, TargetSize };
            for ( const TSharedRef<IRHITextureView> &View : Views )
            {
                FRHIRenderingAttachment Attachment;
                Attachment.View   = View;
                Attachment.LoadOp = ERHIRenderingLoadOp::Clear;
                Attachment.ClearValue =
                    FRHIColorClearValue{ .Color = { ClearColor[0], ClearColor[1], ClearColor[2], ClearColor[3] } };
                Rendering.ColorAttachments.push_back( Attachment );
            }

            const TSharedRef<IRHICommandAllocator> Allocator = *Device.CreateCommandAllocator( ERHIQueueType::Graphics );
            const TSharedRef<IRHICommandList> List           = *Device.CreateCommandList( Allocator );
            LUMEN_CHECK_HAS_VALUE( List->Begin() );
            if ( bInPipelineFirst )
            {
                LUMEN_CHECK_HAS_VALUE( List->SetPipeline( Pipeline ) );
            }
            LUMEN_CHECK_HAS_VALUE( List->BeginRendering( Rendering ) );
            if ( not bInPipelineFirst )
            {
                LUMEN_CHECK_HAS_VALUE( List->SetPipeline( Pipeline ) );
            }
            LUMEN_CHECK_HAS_VALUE( List->Draw( { .VertexCount = 3U } ) );
            LUMEN_CHECK_HAS_VALUE( List->EndRendering() );
            for ( UInt32 Target = 0U; Target < TargetCount; ++Target )
            {
                LUMEN_CHECK_HAS_VALUE( List->CopyTextureToBuffer( Textures[Target], *Readback->GetBuffer( Staging ),
                                                                  { .BufferOffset  = Target * TargetBytes,
                                                                    .RowPitch      = 4ULL * TargetSize,
                                                                    .SlicePitch    = TargetBytes,
                                                                    .TextureOffset = {},
                                                                    .Extent        = { TargetSize, TargetSize, 1U },
                                                                    .Mip           = 0U,
                                                                    .Layer         = 0U,
                                                                    .Aspect        = ERHIFormatAspect::Color } ) );
            }
            LUMEN_CHECK_HAS_VALUE( List->End() );

            FRHISubmitDesc Submit;
            Submit.CommandLists = { List };
            Submit.Completion   = { Queue->GetCompletedValue().Value + 1ULL };
            LUMEN_CHECK_HAS_VALUE( Queue->Submit( Submit ) );
            LUMEN_CHECK_HAS_VALUE( Queue->Wait( Submit.Completion, 5.0 ) );

            const TExpected<FRHIReadbackAllocation, FRHIError> Mapped = Readback->Map( Staging );
            LUMEN_CHECK_HAS_VALUE( Mapped );
            for ( UInt32 Target = 0U; Target < TargetCount; ++Target )
            {
                for ( UInt32 Channel = 0U; Channel < ChannelCount; ++Channel )
                {
                    const Int32 Actual   = static_cast<Int32>( Mapped->MappedData[Target * TargetBytes + Channel] );
                    const Int32 Expected = InCase.Expected[Target][Channel];
                    LUMEN_CHECK_MSG(
                        Actual >= Expected - 1 and Actual <= Expected + 1,
                        std::format( "{}: target {}, channel {} is {}, not {}.", InCase.Name, Target, Channel, Actual, Expected )
                            .c_str() );
                }
            }
        }

    private:

        TSharedRef<IRHIShader> MakeShader ( const ERHIShaderStage InStage, const FStringView InSource )
        {
            const Byte *const Source = reinterpret_cast<const Byte *>( InSource.data() );
            FRHIShaderDesc Desc;
            Desc.Bytecode   = { Source, InSource.size() };
            Desc.Stage      = InStage;
            Desc.EntryPoint = "main";
            Desc.Format     = ERHIShaderFormat::Source;
            return *Device.CreateShader( Desc );
        }

    private:

        IRHIDevice &Device;
        TSharedRef<IRHIQueue> Queue;
        TSharedRef<IRHIShader> VertexShader;
        TSharedRef<IRHIShader> PixelShader;
        TSharedRef<IRHIPipelineLayout> Layout;
        TSharedRef<IRHIReadbackAllocator> Readback;
        FRHIAllocation Staging;
        TVector<TSharedRef<IRHITexture>> Textures;
        TVector<TSharedRef<IRHITextureView>> Views;
    };

    LUMEN_TEST( OpenGLBlendState, EveryAttachmentBlendsAndMasksAsAuthored )
    {
        const TExpected<TSharedRef<IRHIDevice>, FRHIError> Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice();
        LUMEN_CHECK_HAS_VALUE( Device );
        if ( not Device )
        {
            return;
        }

        /**
         * INFO: The cases share one device on purpose: each must undo what the previous left in GL, and the load clear
         *       that follows the masked ones must fill the channels they masked.
         */
        const FBlendCase Cases[] = {
            { "Opaque then premultiplied", { Opaque, Premultiplied }, { { 0, 128, 0, 128 }, { 128, 128, 64, 255 } } },
            { "Additive then subtractive", { Additive, Subtractive }, { { 255, 128, 128, 255 }, { 255, 0, 128, 128 } } },
            { "Masked then darkest", { RedAndBlueOnly, Darkest }, { { 0, 0, 0, 255 }, { 0, 0, 0, 128 } } },
            { "Premultiplied then masked", { Premultiplied, RedAndBlueOnly }, { { 128, 128, 64, 255 }, { 0, 0, 0, 255 } } },
            { "Opaque twice", { Opaque, Opaque }, { { 0, 128, 0, 128 }, { 0, 128, 0, 128 } } },
        };

        FBlendFixture Fixture( **Device );
        for ( const Bool bPipelineFirst : { false, true } )
        {
            for ( const FBlendCase &Case : Cases )
            {
                Fixture.Check( Case, bPipelineFirst );
            }
        }
    }

} // namespace

} // namespace Lumen

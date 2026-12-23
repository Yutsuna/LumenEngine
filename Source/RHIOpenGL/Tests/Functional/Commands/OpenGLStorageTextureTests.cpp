/**
 * @file OpenGLStorageTextureTests.cpp
 * @brief Functional coverage of compute dispatches writing storage textures on a real GL device.
 */

#include "Device/RHIConformanceDeviceFactory.hpp"

#include <Meta/Reflection.hpp>
#include <RHI/Bindings/IRHIBindingLayout.hpp>
#include <RHI/Bindings/IRHIBindingSet.hpp>
#include <RHI/Bindings/RHIBindingLayoutDesc.hpp>
#include <RHI/Bindings/RHIBindingWrite.hpp>
#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Commands/RHITransition.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Memory/IRHIReadbackAllocator.hpp>
#include <RHI/Memory/RHIMemoryClass.hpp>
#include <RHI/Pipelines/IRHIPipeline.hpp>
#include <RHI/Pipelines/IRHIPipelineLayout.hpp>
#include <RHI/Pipelines/RHIComputePipelineDesc.hpp>
#include <RHI/Pipelines/RHIPipelineLayoutDesc.hpp>
#include <RHI/Queue/IRHIQueue.hpp>
#include <RHI/Queue/RHISubmitDesc.hpp>
#include <RHI/Resources/IRHIBuffer.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <RHI/Resources/RHIResourceUsage.hpp>
#include <RHI/Resources/RHITextureDesc.hpp>
#include <RHI/Shaders/IRHIShader.hpp>
#include <RHI/Shaders/RHIShaderDesc.hpp>
#include <RHI/Types/RHIResourceState.hpp>
#include <RHI/Types/RHIShaderFormat.hpp>
#include <RHI/Types/RHIShaderStage.hpp>
#include <Templates/Array.hpp>
#include <Tests/UnitTest.hpp>

namespace Lumen
{

namespace
{

    using namespace RHI;

    constexpr UInt32 ImageExtent = 16U;

    /** Writes its coordinates to the first image, through a second one, so both units and their order are proven. */
    constexpr FStringView WriteSource =
        "#version 460 core\n"
        "layout( local_size_x = 8, local_size_y = 8 ) in;\n"
        "layout( binding = 0, r32ui ) uniform uimage2D Scratch;\n"
        "layout( binding = 1, rgba8 ) writeonly uniform image2D Target;\n"
        "void main ()\n"
        "{\n"
        "    const ivec2 Pixel = ivec2( gl_GlobalInvocationID.xy );\n"
        "    imageStore( Scratch, Pixel, uvec4( gl_GlobalInvocationID.x + 16u * gl_GlobalInvocationID.y ) );\n"
        "    memoryBarrierImage();\n"
        "    const uint Value = imageLoad( Scratch, Pixel ).x;\n"
        "    imageStore( Target, Pixel, vec4( float( Value & 15u ), float( Value >> 4u ), 7.0, 255.0 ) / 255.0 );\n"
        "}\n";

    /** Shows the last vector of the largest inline constant block a list accepts. */
    constexpr FStringView ConstantSource =
        "#version 460 core\n"
        "layout( local_size_x = 8, local_size_y = 8 ) in;\n"
        "layout( std140, binding = 0 ) uniform Constants { uvec4 Values[32]; };\n"
        "layout( binding = 0, r32ui ) uniform uimage2D Scratch;\n"
        "layout( binding = 1, rgba8 ) writeonly uniform image2D Target;\n"
        "void main ()\n"
        "{\n"
        "    imageStore( Target, ivec2( gl_GlobalInvocationID.xy ), vec4( Values[31] ) / 255.0 );\n"
        "}\n";

    /** Three programs that hand a value from one image to the other, each declaring only the access it needs. */
    constexpr FStringView ChainWriteSource =
        "#version 460 core\n"
        "layout( local_size_x = 8, local_size_y = 8 ) in;\n"
        "layout( binding = 1, rgba8 ) writeonly uniform image2D Target;\n"
        "void main ()\n"
        "{\n"
        "    imageStore( Target, ivec2( gl_GlobalInvocationID.xy ), vec4( gl_GlobalInvocationID.xy, 5.0, 255.0 ) / 255.0 );\n"
        "}\n";
    constexpr FStringView ChainReadSource =
        "#version 460 core\n"
        "layout( local_size_x = 8, local_size_y = 8 ) in;\n"
        "layout( binding = 0, r32ui ) writeonly uniform uimage2D Scratch;\n"
        "layout( binding = 1, rgba8 ) readonly uniform image2D Target;\n"
        "void main ()\n"
        "{\n"
        "    const ivec2 Pixel = ivec2( gl_GlobalInvocationID.xy );\n"
        "    const uvec3 Value = uvec3( imageLoad( Target, Pixel ).xyz * 255.0 + 0.5 );\n"
        "    imageStore( Scratch, Pixel, uvec4( Value.x | ( Value.y << 8u ) | ( Value.z << 16u ) ) );\n"
        "}\n";
    constexpr FStringView ChainReturnSource =
        "#version 460 core\n"
        "layout( local_size_x = 8, local_size_y = 8 ) in;\n"
        "layout( binding = 0, r32ui ) readonly uniform uimage2D Scratch;\n"
        "layout( binding = 1, rgba8 ) writeonly uniform image2D Target;\n"
        "void main ()\n"
        "{\n"
        "    const ivec2 Pixel = ivec2( gl_GlobalInvocationID.xy );\n"
        "    const uint Value  = imageLoad( Scratch, Pixel ).x;\n"
        "    imageStore( Target, Pixel, vec4( Value & 255u, ( Value >> 8u ) & 255u, ( Value >> 16u ) + 1u, 255u ) / 255.0 );\n"
        "}\n";

    struct FTestImage final
    {
        TSharedRef<IRHITexture> Texture;
        TSharedRef<IRHITextureView> View;
    };

    /* */

    [[nodiscard]] FTestImage MakeImage ( const TSharedRef<IRHIDevice> &InDevice, const ERHIFormat InFormat )
    {
        const TExpected<TSharedRef<IRHITexture>, FRHIError> Texture =
            InDevice->CreateTexture( { .Extent         = { ImageExtent, ImageExtent, 1U },
                                       .Format         = InFormat,
                                       .Usage          = ERHIResourceUsage::UnorderedAccess | ERHIResourceUsage::CopySource,
                                       .OptimizedClear = {} } );
        LUMEN_CHECK_TRUE( Texture.HasValue() );
        FRHITextureViewDesc ViewDesc;
        ViewDesc.Texture                                             = *Texture;
        const TExpected<TSharedRef<IRHITextureView>, FRHIError> View = InDevice->CreateTextureView( ViewDesc );
        LUMEN_CHECK_TRUE( View.HasValue() );
        return { .Texture = *Texture, .View = *View };
    }

    /* */

    /**
     * @brief Dispatches each source in turn over two images bound once, at slots 3 and 7, and returns the bytes of the
     *        second one.
     * @details InConstants is written at offset zero before the first dispatch when it is not empty.
     */
    [[nodiscard]] TVector<Byte> DispatchAndReadTarget ( const TSpan<const FStringView> InSources,
                                                        const TSpan<const Byte> InConstants )
    {
        const TExpected<TSharedRef<IRHIDevice>, FRHIError> Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice();
        LUMEN_CHECK_TRUE( Device.HasValue() );
        const FTestImage Scratch = MakeImage( *Device, ERHIFormat::R32Uint );
        const FTestImage Target  = MakeImage( *Device, ERHIFormat::RGBA8Unorm );

        FRHIBindingLayoutDesc LayoutDesc;
        LayoutDesc.Entries = { { .Slot = 3U, .Type = ERHIBindingType::StorageTexture, .Stages = ERHIShaderStage::Compute },
                               { .Slot = 7U, .Type = ERHIBindingType::StorageTexture, .Stages = ERHIShaderStage::Compute } };
        const TExpected<TSharedRef<IRHIBindingLayout>, FRHIError> BindingLayout = ( *Device )->CreateBindingLayout( LayoutDesc );
        LUMEN_CHECK_TRUE( BindingLayout.HasValue() );
        const TExpected<TSharedRef<IRHIBindingSet>, FRHIError> Set = ( *Device )->CreateBindingSet( *BindingLayout );
        LUMEN_CHECK_TRUE( Set.HasValue() );
        const FRHIBindingWrite Writes[] = { { .Slot = 3U, .Resource = FRHITextureBinding{ .View = Scratch.View } },
                                            { .Slot = 7U, .Resource = FRHITextureBinding{ .View = Target.View } } };
        LUMEN_CHECK_TRUE( ( *Set )->Write( Writes ).HasValue() );

        FRHIPipelineLayoutDesc PipelineLayoutDesc;
        PipelineLayoutDesc.BindingLayouts = { *BindingLayout };
        if ( not InConstants.empty() )
        {
            PipelineLayoutDesc.InlineConstants.push_back(
                { .Offset = 0U, .Size = static_cast<UInt32>( InConstants.size() ), .Stages = ERHIShaderStage::Compute } );
        }
        const TExpected<TSharedRef<IRHIPipelineLayout>, FRHIError> Layout =
            ( *Device )->CreatePipelineLayout( PipelineLayoutDesc );
        LUMEN_CHECK_TRUE( Layout.HasValue() );

        TVector<TSharedRef<IRHIPipeline>> Pipelines;
        for ( const FStringView Source : InSources )
        {
            const TVector<Byte> SourceBytes( reinterpret_cast<const Byte *>( Source.data() ),
                                             reinterpret_cast<const Byte *>( Source.data() + Source.size() ) );
            FRHIShaderDesc ShaderDesc;
            ShaderDesc.Bytecode                                       = SourceBytes;
            ShaderDesc.Stage                                          = ERHIShaderStage::Compute;
            ShaderDesc.EntryPoint                                     = "main";
            ShaderDesc.Format                                         = ERHIShaderFormat::Source;
            const TExpected<TSharedRef<IRHIShader>, FRHIError> Shader = ( *Device )->CreateShader( ShaderDesc );
            LUMEN_CHECK_TRUE( Shader.HasValue() );
            const TExpected<TSharedRef<IRHIPipeline>, FRHIError> Pipeline =
                ( *Device )->CreateComputePipeline( { .Shader = *Shader, .Layout = *Layout } );
            LUMEN_CHECK_TRUE( Pipeline.HasValue() );
            Pipelines.push_back( *Pipeline );
        }

        constexpr UInt64 ReadbackBytes = static_cast<UInt64>( ImageExtent ) * ImageExtent * 4ULL;
        const TExpected<TSharedRef<IRHIReadbackAllocator>, FRHIError> ReadbackAllocator =
            ( *Device )->CreateReadbackAllocator( ReadbackBytes );
        LUMEN_CHECK_TRUE( ReadbackAllocator.HasValue() );
        const TExpected<FRHIAllocation, FRHIError> Allocation =
            ( *ReadbackAllocator )
                ->Allocate( { .Size = ReadbackBytes, .Alignment = 16ULL, .MemoryClass = ERHIMemoryClass::Readback } );
        LUMEN_CHECK_TRUE( Allocation.HasValue() );
        const TExpected<TSharedRef<IRHIBuffer>, FRHIError> Buffer = ( *ReadbackAllocator )->GetBuffer( *Allocation );
        LUMEN_CHECK_TRUE( Buffer.HasValue() );

        TSharedRef<IRHICommandAllocator> Allocator = *( *Device )->CreateCommandAllocator( ERHIQueueType::Graphics );
        TSharedRef<IRHICommandList> List           = *( *Device )->CreateCommandList( Allocator );
        LUMEN_CHECK_TRUE( List->Begin().HasValue() );
        LUMEN_CHECK_TRUE( List->SetPipeline( Pipelines.front() ).HasValue() );
        LUMEN_CHECK_TRUE( List->SetBindingSet( 0U, *Set ).HasValue() );
        if ( not InConstants.empty() )
        {
            LUMEN_CHECK_TRUE( List->SetInlineConstants( ERHIShaderStage::Compute, 0U, InConstants ).HasValue() );
        }
        for ( USize Index = 0ULL; Index < Pipelines.size(); ++Index )
        {
            if ( Index > 0ULL )
            {
                const FRHITransition Written[] = { FRHITextureTransition{ .Texture = Scratch.Texture,
                                                                          .Range   = {},
                                                                          .Before  = ERHIResourceState::UnorderedAccess,
                                                                          .After   = ERHIResourceState::UnorderedAccess },
                                                   FRHITextureTransition{ .Texture = Target.Texture,
                                                                          .Range   = {},
                                                                          .Before  = ERHIResourceState::UnorderedAccess,
                                                                          .After   = ERHIResourceState::UnorderedAccess } };
                LUMEN_CHECK_TRUE( List->Transition( Written ).HasValue() );
                LUMEN_CHECK_TRUE( List->SetPipeline( Pipelines[Index] ).HasValue() );
            }
            LUMEN_CHECK_TRUE( List->Dispatch( { ImageExtent / 8U, ImageExtent / 8U, 1U } ).HasValue() );
        }
        const FRHITransition ToCopy[] = { FRHITextureTransition{ .Texture = Target.Texture,
                                                                 .Range   = {},
                                                                 .Before  = ERHIResourceState::UnorderedAccess,
                                                                 .After   = ERHIResourceState::CopySource } };
        LUMEN_CHECK_TRUE( List->Transition( ToCopy ).HasValue() );
        const FRHIBufferTextureCopy CopyDesc{ .BufferOffset  = 0ULL,
                                              .RowPitch      = static_cast<UInt64>( ImageExtent ) * 4ULL,
                                              .SlicePitch    = ReadbackBytes,
                                              .TextureOffset = {},
                                              .Extent        = { ImageExtent, ImageExtent, 1U },
                                              .Mip           = 0U,
                                              .Layer         = 0U,
                                              .Aspect        = ERHIFormatAspect::Color };
        LUMEN_CHECK_TRUE( List->CopyTextureToBuffer( Target.Texture, *Buffer, CopyDesc ).HasValue() );
        LUMEN_CHECK_TRUE( List->End().HasValue() );

        TSharedRef<IRHIQueue> Queue = *( *Device )->GetQueue( ERHIQueueType::Graphics, 0U );
        FRHISubmitDesc Submit;
        Submit.CommandLists = { List };
        Submit.Completion   = { Queue->GetCompletedValue().Value + 1ULL };
        LUMEN_CHECK_TRUE( Queue->Submit( Submit ).HasValue() );
        LUMEN_CHECK_TRUE( Queue->Wait( Submit.Completion, 5.0 ).HasValue() );

        const TExpected<FRHIReadbackAllocation, FRHIError> Mapped = ( *ReadbackAllocator )->Map( *Allocation );
        LUMEN_CHECK_TRUE( Mapped.HasValue() );
        const TSpan<const Byte> Data = Mapped->MappedData;
        LUMEN_CHECK_EQ( Data.size(), static_cast<USize>( ReadbackBytes ) );
        return { Data.begin(), Data.end() };
    }

} // namespace

/** A wrong constant in the format table only shows when the driver is asked for the texture. */
LUMEN_TEST( OpenGLStorageTexture, EveryUncompressedFormatGetsStorage )
{
    const TExpected<TSharedRef<IRHIDevice>, FRHIError> Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice();
    LUMEN_CHECK( Device );

    for ( UInt16 Value = static_cast<UInt16>( ERHIFormat::R8Unorm ); Value <= static_cast<UInt16>( ERHIFormat::D32FloatS8Uint );
          ++Value )
    {
        FRHITextureDesc Desc;
        Desc.Extent        = { ImageExtent, ImageExtent, 1U };
        Desc.Format        = static_cast<ERHIFormat>( Value );
        Desc.Usage         = ERHIResourceUsage::ShaderResource;
        const auto Texture = ( *Device )->CreateTexture( Desc );
        LUMEN_CHECK_MSG( Texture.HasValue(), Meta::EnumName( Desc.Format ) );
    }
}

/**
 * INFO: A storage texture bound to a compute pipeline must reach its image unit at replay. Before that binding
 *       existed the dispatch ran on unbound units and every pixel stayed at zero without any error.
 */

LUMEN_TEST( OpenGLStorageTexture, DispatchWritesEveryBoundImage )
{
    const TVector<Byte> Data = DispatchAndReadTarget( { &WriteSource, 1ULL }, {} );
    for ( UInt32 PixelY = 0U; PixelY < ImageExtent; ++PixelY )
    {
        for ( UInt32 PixelX = 0U; PixelX < ImageExtent; ++PixelX )
        {
            const USize Offset = ( static_cast<USize>( PixelY ) * ImageExtent + PixelX ) * 4ULL;
            LUMEN_CHECK_EQ( static_cast<UInt32>( Data[Offset] ), PixelX );
            LUMEN_CHECK_EQ( static_cast<UInt32>( Data[Offset + 1ULL] ), PixelY );
            LUMEN_CHECK_EQ( static_cast<UInt32>( Data[Offset + 2ULL] ), 7U );
        }
    }
}

LUMEN_TEST( OpenGLStorageTexture, DispatchReadsTheLastBytesOfTheLargestInlineBlock )
{
    TArray<UInt32, 128U> Constants{};
    Constants[124U] = 10U;
    Constants[125U] = 20U;
    Constants[126U] = 30U;
    Constants[127U] = 40U;

    const TVector<Byte> Data = DispatchAndReadTarget(
        { &ConstantSource, 1ULL }, { reinterpret_cast<const Byte *>( Constants.data() ), sizeof( Constants ) } );
    const USize Last = Data.size() - 4ULL;
    LUMEN_CHECK_EQ( static_cast<UInt32>( Data[Last] ), 10U );
    LUMEN_CHECK_EQ( static_cast<UInt32>( Data[Last + 1ULL] ), 20U );
    LUMEN_CHECK_EQ( static_cast<UInt32>( Data[Last + 2ULL] ), 30U );
    LUMEN_CHECK_EQ( static_cast<UInt32>( Data[Last + 3ULL] ), 40U );
}

/**
 * INFO: The set stays bound across the three pipelines, as every other binding does. The AMD driver needs its images
 *       bound again after each pipeline and barrier: the second dispatch read zeros otherwise.
 */

LUMEN_TEST( OpenGLStorageTexture, ImagesStayBoundAcrossPipelinesAndBarriers )
{
    const FStringView Sources[] = { ChainWriteSource, ChainReadSource, ChainReturnSource };
    const TVector<Byte> Data    = DispatchAndReadTarget( Sources, {} );
    for ( UInt32 PixelY = 0U; PixelY < ImageExtent; ++PixelY )
    {
        for ( UInt32 PixelX = 0U; PixelX < ImageExtent; ++PixelX )
        {
            const USize Offset = ( static_cast<USize>( PixelY ) * ImageExtent + PixelX ) * 4ULL;
            LUMEN_CHECK_EQ( static_cast<UInt32>( Data[Offset] ), PixelX );
            LUMEN_CHECK_EQ( static_cast<UInt32>( Data[Offset + 1ULL] ), PixelY );
            LUMEN_CHECK_EQ( static_cast<UInt32>( Data[Offset + 2ULL] ), 6U );
        }
    }
}

} // namespace Lumen

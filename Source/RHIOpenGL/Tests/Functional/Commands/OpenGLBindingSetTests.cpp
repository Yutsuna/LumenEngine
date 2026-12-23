/**
 * @file OpenGLBindingSetTests.cpp
 * @brief Functional coverage of several binding sets in one pipeline layout, and of half-float copies, on a real GL device.
 */

#include "Device/RHIConformanceDeviceFactory.hpp"

#include <RHI/Bindings/IRHIBindingLayout.hpp>
#include <RHI/Bindings/IRHIBindingSet.hpp>
#include <RHI/Bindings/RHIBindingLayoutDesc.hpp>
#include <RHI/Bindings/RHIBindingWrite.hpp>
#include <RHI/Commands/IRHICommandAllocator.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Commands/RHIDrawArguments.hpp>
#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <RHI/Commands/RHITransition.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Memory/IRHIReadbackAllocator.hpp>
#include <RHI/Memory/IRHIUploadAllocator.hpp>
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

#include <cstring>

namespace Lumen
{

namespace
{

    using namespace RHI;

    constexpr UInt32 SideLength  = 8U;
    constexpr UInt64 PixelCount  = static_cast<UInt64>( SideLength ) * SideLength;
    constexpr UInt64 SourceBytes = PixelCount * 8ULL;
    constexpr UInt64 TargetBytes = PixelCount * 4ULL;

    /** Half-float encodings of the values the textures are filled with. */
    constexpr UInt16 HalfZero    = 0x0000U;
    constexpr UInt16 HalfQuarter = 0x3400U;
    constexpr UInt16 HalfHalf    = 0x3800U;
    constexpr UInt16 HalfOne     = 0x3C00U;

    using FHalfPixel = TArray<UInt16, 4U>;

    /** Shows the texture of each set in channels of its own. */
    constexpr FStringView CombineSource =
        "#version 460 core\n"
        "layout( local_size_x = 8, local_size_y = 8 ) in;\n"
        "layout( binding = 0 ) uniform sampler2D First;\n"
        "layout( binding = 1 ) uniform sampler2D Second;\n"
        "layout( binding = 0, rgba8 ) writeonly uniform image2D Target;\n"
        "void main ()\n"
        "{\n"
        "    const ivec2 Pixel = ivec2( gl_GlobalInvocationID.xy );\n"
        "    imageStore( Target, Pixel, vec4( texelFetch( First, Pixel, 0 ).rg, texelFetch( Second, Pixel, 0 ).rg ) );\n"
        "}\n";

    struct FBoundTexture final
    {
        TSharedRef<IRHITexture> Texture;
        TSharedRef<IRHITextureView> View;
    };

    /* */

    [[nodiscard]] FBoundTexture
    MakeTexture ( const TSharedRef<IRHIDevice> &InDevice, const ERHIFormat InFormat, const ERHIResourceUsage InUsage )
    {
        const TExpected<TSharedRef<IRHITexture>, FRHIError> Texture = InDevice->CreateTexture(
            { .Extent = { SideLength, SideLength, 1U }, .Format = InFormat, .Usage = InUsage, .OptimizedClear = {} } );
        LUMEN_CHECK_TRUE( Texture.HasValue() );
        FRHITextureViewDesc ViewDesc;
        ViewDesc.Texture                                             = *Texture;
        const TExpected<TSharedRef<IRHITextureView>, FRHIError> View = InDevice->CreateTextureView( ViewDesc );
        LUMEN_CHECK_TRUE( View.HasValue() );
        return { .Texture = *Texture, .View = *View };
    }

    /* */

    [[nodiscard]] FRHIBufferTextureCopy MakeWholeCopy ( const UInt64 InBytesPerPixel ) noexcept
    {
        return { .BufferOffset  = 0ULL,
                 .RowPitch      = InBytesPerPixel * SideLength,
                 .SlicePitch    = InBytesPerPixel * PixelCount,
                 .TextureOffset = {},
                 .Extent        = { SideLength, SideLength, 1U },
                 .Mip           = 0U,
                 .Layer         = 0U,
                 .Aspect        = ERHIFormatAspect::Color };
    }

    /* */

    /** @brief Records and runs one command list, and waits for its end. */
    template <typename TRecorder> void RunCommands ( const TSharedRef<IRHIDevice> &InDevice, TRecorder &&InRecorder )
    {
        TSharedRef<IRHICommandAllocator> Allocator = *InDevice->CreateCommandAllocator( ERHIQueueType::Graphics );
        TSharedRef<IRHICommandList> List           = *InDevice->CreateCommandList( Allocator );
        LUMEN_CHECK_TRUE( List->Begin().HasValue() );
        InRecorder( *List );
        LUMEN_CHECK_TRUE( List->End().HasValue() );

        TSharedRef<IRHIQueue> Queue = *InDevice->GetQueue( ERHIQueueType::Graphics, 0U );
        FRHISubmitDesc Submit;
        Submit.CommandLists = { List };
        Submit.Completion   = { Queue->GetCompletedValue().Value + 1ULL };
        LUMEN_CHECK_TRUE( Queue->Submit( Submit ).HasValue() );
        LUMEN_CHECK_TRUE( Queue->Wait( Submit.Completion, 5.0 ).HasValue() );
    }

    /* */

    /** @brief Fills a half-float texture with one value. */
    void
    FillTexture ( const TSharedRef<IRHIDevice> &InDevice, const TSharedRef<IRHITexture> &InTexture, const FHalfPixel &InPixel )
    {
        const TExpected<TSharedRef<IRHIUploadAllocator>, FRHIError> Allocator = InDevice->CreateUploadAllocator( SourceBytes );
        LUMEN_CHECK_TRUE( Allocator.HasValue() );
        const TExpected<FRHIUploadAllocation, FRHIError> Staging =
            ( *Allocator )->Allocate( { .Size = SourceBytes, .Alignment = 16ULL, .MemoryClass = ERHIMemoryClass::Upload } );
        LUMEN_CHECK_TRUE( Staging.HasValue() );
        for ( UInt64 Pixel = 0ULL; Pixel < PixelCount; ++Pixel )
        {
            std::memcpy( Staging->MappedData.data() + Pixel * sizeof( FHalfPixel ), InPixel.data(), sizeof( FHalfPixel ) );
        }
        RunCommands( InDevice, [&] ( IRHICommandList &InList )
        {
            LUMEN_CHECK_TRUE( InList.CopyBufferToTexture( Staging->Buffer, InTexture, MakeWholeCopy( 8ULL ) ).HasValue() );
        } );
    }

    /* */

    [[nodiscard]] TVector<Byte>
    ReadTexture ( const TSharedRef<IRHIDevice> &InDevice, const TSharedRef<IRHITexture> &InTexture, const UInt64 InBytesPerPixel )
    {
        const UInt64 Size                                                       = InBytesPerPixel * PixelCount;
        const TExpected<TSharedRef<IRHIReadbackAllocator>, FRHIError> Allocator = InDevice->CreateReadbackAllocator( Size );
        LUMEN_CHECK_TRUE( Allocator.HasValue() );
        const TExpected<FRHIAllocation, FRHIError> Allocation =
            ( *Allocator )->Allocate( { .Size = Size, .Alignment = 16ULL, .MemoryClass = ERHIMemoryClass::Readback } );
        LUMEN_CHECK_TRUE( Allocation.HasValue() );
        const TExpected<TSharedRef<IRHIBuffer>, FRHIError> Buffer = ( *Allocator )->GetBuffer( *Allocation );
        LUMEN_CHECK_TRUE( Buffer.HasValue() );
        RunCommands( InDevice, [&] ( IRHICommandList &InList )
        {
            LUMEN_CHECK_TRUE( InList.CopyTextureToBuffer( InTexture, *Buffer, MakeWholeCopy( InBytesPerPixel ) ).HasValue() );
        } );
        const TExpected<FRHIReadbackAllocation, FRHIError> Mapped = ( *Allocator )->Map( *Allocation );
        LUMEN_CHECK_TRUE( Mapped.HasValue() );
        return { Mapped->MappedData.begin(), Mapped->MappedData.end() };
    }

    /* */

    [[nodiscard]] TSharedRef<IRHIBindingLayout> MakeLayout ( const TSharedRef<IRHIDevice> &InDevice,
                                                             const TVector<FRHIBindingLayoutEntry> &InEntries )
    {
        FRHIBindingLayoutDesc Desc;
        Desc.Entries                                                     = InEntries;
        const TExpected<TSharedRef<IRHIBindingLayout>, FRHIError> Layout = InDevice->CreateBindingLayout( Desc );
        LUMEN_CHECK_TRUE( Layout.HasValue() );
        return *Layout;
    }

    /* */

    [[nodiscard]] TSharedRef<IRHIBindingSet> MakeSet ( const TSharedRef<IRHIDevice> &InDevice,
                                                       const TSharedRef<IRHIBindingLayout> &InLayout,
                                                       const TSpan<const FRHIBindingWrite> InWrites )
    {
        const TExpected<TSharedRef<IRHIBindingSet>, FRHIError> Set = InDevice->CreateBindingSet( InLayout );
        LUMEN_CHECK_TRUE( Set.HasValue() );
        LUMEN_CHECK_TRUE( ( *Set )->Write( InWrites ).HasValue() );
        return *Set;
    }

} // namespace

/** The copy wrote four bytes for every component of two: the buffer held floats, and was too small for them. */
LUMEN_TEST( OpenGLHalfFloat, ReadsBackAsHalfFloats )
{
    const TExpected<TSharedRef<IRHIDevice>, FRHIError> Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice();
    LUMEN_CHECK_TRUE( Device.HasValue() );
    const FBoundTexture Source =
        MakeTexture( *Device, ERHIFormat::RGBA16Float, ERHIResourceUsage::RenderTarget | ERHIResourceUsage::CopySource );
    RunCommands( *Device, [&] ( IRHICommandList &InList )
    {
        FRHIRenderingAttachment Attachment;
        Attachment.View       = Source.View;
        Attachment.LoadOp     = ERHIRenderingLoadOp::Clear;
        Attachment.ClearValue = FRHIColorClearValue{ .Color = { 1.0F, 0.25F, 0.5F, 0.0F } };
        FRHIRenderingDesc Rendering;
        Rendering.Area = { 0, 0, SideLength, SideLength };
        Rendering.ColorAttachments.push_back( Attachment );
        LUMEN_CHECK_TRUE( InList.BeginRendering( Rendering ).HasValue() );
        LUMEN_CHECK_TRUE( InList.EndRendering().HasValue() );
    } );

    const FHalfPixel Expected = { HalfOne, HalfQuarter, HalfHalf, HalfZero };
    const TVector<Byte> Data  = ReadTexture( *Device, Source.Texture, sizeof( FHalfPixel ) );
    LUMEN_CHECK_EQ( Data.size(), static_cast<USize>( SourceBytes ) );
    for ( USize Offset = 0ULL; Offset < Data.size(); Offset += sizeof( FHalfPixel ) )
    {
        LUMEN_CHECK_EQ( std::memcmp( Data.data() + Offset, Expected.data(), sizeof( FHalfPixel ) ), 0 );
    }
}

/**
 * INFO: The second set used to be recorded where the replay did not look, and binding the first one again freed the
 *       units of the second: either way the shader read nothing from it.
 */

LUMEN_TEST( OpenGLBindingSets, EverySetKeepsItsOwnUnits )
{
    const TExpected<TSharedRef<IRHIDevice>, FRHIError> Device = RHI::Tests::GetRHIConformanceDeviceFactory().CreateDevice();
    LUMEN_CHECK_TRUE( Device.HasValue() );
    constexpr ERHIResourceUsage SourceUsage = ERHIResourceUsage::ShaderResource | ERHIResourceUsage::CopyDestination;
    const FBoundTexture First               = MakeTexture( *Device, ERHIFormat::RGBA16Float, SourceUsage );
    const FBoundTexture Second              = MakeTexture( *Device, ERHIFormat::RGBA16Float, SourceUsage );
    const FBoundTexture Target =
        MakeTexture( *Device, ERHIFormat::RGBA8Unorm, ERHIResourceUsage::UnorderedAccess | ERHIResourceUsage::CopySource );
    FillTexture( *Device, First.Texture, { HalfOne, HalfZero, HalfZero, HalfZero } );
    FillTexture( *Device, Second.Texture, { HalfZero, HalfOne, HalfZero, HalfZero } );

    const TSharedRef<IRHIBindingLayout> FirstLayout =
        MakeLayout( *Device, { { .Slot = 0U, .Type = ERHIBindingType::Texture, .Stages = ERHIShaderStage::Compute } } );
    const TSharedRef<IRHIBindingLayout> SecondLayout =
        MakeLayout( *Device, { { .Slot = 0U, .Type = ERHIBindingType::Texture, .Stages = ERHIShaderStage::Compute },
                               { .Slot = 1U, .Type = ERHIBindingType::StorageTexture, .Stages = ERHIShaderStage::Compute } } );
    const FRHIBindingWrite FirstWrites[]       = { { .Slot = 0U, .Resource = FRHITextureBinding{ .View = First.View } } };
    const FRHIBindingWrite SecondWrites[]      = { { .Slot = 0U, .Resource = FRHITextureBinding{ .View = Second.View } },
                                                   { .Slot = 1U, .Resource = FRHITextureBinding{ .View = Target.View } } };
    const TSharedRef<IRHIBindingSet> FirstSet  = MakeSet( *Device, FirstLayout, FirstWrites );
    const TSharedRef<IRHIBindingSet> SecondSet = MakeSet( *Device, SecondLayout, SecondWrites );

    FRHIPipelineLayoutDesc LayoutDesc;
    LayoutDesc.BindingLayouts                                         = { FirstLayout, SecondLayout };
    const TExpected<TSharedRef<IRHIPipelineLayout>, FRHIError> Layout = ( *Device )->CreatePipelineLayout( LayoutDesc );
    LUMEN_CHECK_TRUE( Layout.HasValue() );
    const TVector<Byte> Source( reinterpret_cast<const Byte *>( CombineSource.data() ),
                                reinterpret_cast<const Byte *>( CombineSource.data() + CombineSource.size() ) );
    FRHIShaderDesc ShaderDesc;
    ShaderDesc.Bytecode                                       = Source;
    ShaderDesc.Stage                                          = ERHIShaderStage::Compute;
    ShaderDesc.EntryPoint                                     = "main";
    ShaderDesc.Format                                         = ERHIShaderFormat::Source;
    const TExpected<TSharedRef<IRHIShader>, FRHIError> Shader = ( *Device )->CreateShader( ShaderDesc );
    LUMEN_CHECK_TRUE( Shader.HasValue() );
    const TExpected<TSharedRef<IRHIPipeline>, FRHIError> Pipeline =
        ( *Device )->CreateComputePipeline( { .Shader = *Shader, .Layout = *Layout } );
    LUMEN_CHECK_TRUE( Pipeline.HasValue() );

    RunCommands( *Device, [&] ( IRHICommandList &InList )
    {
        LUMEN_CHECK_TRUE( InList.SetPipeline( *Pipeline ).HasValue() );
        LUMEN_CHECK_TRUE( InList.SetBindingSet( 1U, SecondSet ).HasValue() );
        LUMEN_CHECK_TRUE( InList.SetBindingSet( 0U, FirstSet ).HasValue() );
        LUMEN_CHECK_TRUE( InList.Dispatch( { 1U, 1U, 1U } ).HasValue() );
        const FRHITransition ToCopy[] = { FRHITextureTransition{ .Texture = Target.Texture,
                                                                 .Range   = {},
                                                                 .Before  = ERHIResourceState::UnorderedAccess,
                                                                 .After   = ERHIResourceState::CopySource } };
        LUMEN_CHECK_TRUE( InList.Transition( ToCopy ).HasValue() );
    } );

    const TVector<Byte> Data = ReadTexture( *Device, Target.Texture, 4ULL );
    LUMEN_CHECK_EQ( Data.size(), static_cast<USize>( TargetBytes ) );
    for ( USize Offset = 0ULL; Offset < Data.size(); Offset += 4ULL )
    {
        LUMEN_CHECK_EQ( static_cast<UInt32>( Data[Offset] ), 255U );
        LUMEN_CHECK_EQ( static_cast<UInt32>( Data[Offset + 1ULL] ), 0U );
        LUMEN_CHECK_EQ( static_cast<UInt32>( Data[Offset + 2ULL] ), 0U );
        LUMEN_CHECK_EQ( static_cast<UInt32>( Data[Offset + 3ULL] ), 255U );
    }
}

} // namespace Lumen

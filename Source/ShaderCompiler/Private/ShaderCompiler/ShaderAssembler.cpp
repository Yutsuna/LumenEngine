/**
 * @file ShaderAssembler.cpp
 * @brief Implements the compiled-output to Renderer-description mapping.
 */

#include <Algo/ForEach.hpp>
#include <Algo/Sort.hpp>
#include <String/StringUtils.hpp>
#include <Templates/Hash.hpp>

#include <ShaderCompiler/ShaderProgramAssembler.hpp>

/**
 * Private
 */

namespace
{

/** @brief Per-slot stages discovered across the vertex and pixel shaders. */
struct FMergedBinding final
{
    Lumen::UInt32 Slot  = 0U;
    Lumen::Bool bVertex = false;
    Lumen::Bool bPixel  = false;
    Lumen::FString Name;
};

} // namespace

/**
 * Public
 */

Lumen::FRenderExtensionExpected Lumen::FShaderProgramAssembler::Assemble ( const FShaderProgramDesc &InProgram,
                                                                           const FShaderCompileOutput &InVertex,
                                                                           const FShaderCompileOutput &InPixel,
                                                                           IRenderFeatureHost &InHost,
                                                                           FAssembledProgram &OutAssembled ) noexcept
{
    const UInt32 VertexConstantBytes = InVertex.ResourceTable.InlineConstantBytes;
    const UInt32 PixelConstantBytes  = InPixel.ResourceTable.InlineConstantBytes;
    if ( VertexConstantBytes > 0U and PixelConstantBytes > 0U and VertexConstantBytes != PixelConstantBytes )
    {
        return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                                      .Message = "Vertex and pixel inline constant blocks differ." } );
    }
    const UInt32 ConstantBytes = VertexConstantBytes > PixelConstantBytes ? VertexConstantBytes : PixelConstantBytes;

    FRenderShaderDesc VertexDesc;
    VertexDesc.Stage               = ERenderShaderStage::Vertex;
    VertexDesc.Format              = InVertex.Format;
    VertexDesc.EntryPoint          = InVertex.EntryPoint;
    VertexDesc.Bytecode            = TSpan<const Byte>( InVertex.Code.data(), InVertex.Code.size() );
    VertexDesc.InlineConstantBytes = VertexConstantBytes;
    LUMEN_EXPECT( VertexShader, InHost.CreateShader( VertexDesc ) );

    FRenderShaderDesc PixelDesc;
    PixelDesc.Stage               = ERenderShaderStage::Pixel;
    PixelDesc.Format              = InPixel.Format;
    PixelDesc.EntryPoint          = InPixel.EntryPoint;
    PixelDesc.Bytecode            = TSpan<const Byte>( InPixel.Code.data(), InPixel.Code.size() );
    PixelDesc.InlineConstantBytes = PixelConstantBytes;
    LUMEN_EXPECT( PixelShader, InHost.CreateShader( PixelDesc ) );

    TMap<UInt32, FMergedBinding> Merged;
    Algo::ForEach( InVertex.ResourceTable.Bindings, [&Merged] ( const FShaderResourceBinding &InBinding ) noexcept
    {
        FMergedBinding &Entry = Merged[InBinding.Slot];
        Entry.Slot            = InBinding.Slot;
        Entry.bVertex         = true;
        Entry.Name            = InBinding.Name;
    } );
    Algo::ForEach( InPixel.ResourceTable.Bindings, [&Merged] ( const FShaderResourceBinding &InBinding ) noexcept
    {
        FMergedBinding &Entry = Merged[InBinding.Slot];
        Entry.Slot            = InBinding.Slot;
        Entry.bPixel          = true;
        Entry.Name            = InBinding.Name;
    } );

    TVector<FMergedBinding> Sorted;
    Sorted.reserve( Merged.size() );
    Algo::ForEach( Merged, [&Sorted] ( const auto &InEntry ) noexcept
    {
        Sorted.push_back( InEntry.second );
    } );
    Algo::Sort( Sorted, [] ( const FMergedBinding &InLeft, const FMergedBinding &InRight ) noexcept -> Bool
    {
        return InLeft.Slot < InRight.Slot;
    } );

    // One pass after sorting: if slot i is not i, either a slot is missing or duplicated.
    for ( USize Index = 0U; Index < Sorted.size(); ++Index )
    {
        if ( Sorted[Index].Slot != Index )
        {
            return MakeUnexpected( FRenderExtensionError{ .Code    = ERenderExtensionErrorCode::InvalidDesc,
                                                          .Message = "Reflected binding slots must be contiguous." } );
        }
    }
    const UInt32 SlotCount = static_cast<UInt32>( Sorted.size() );

    FRenderBindingLayoutDesc LayoutDesc;
    Algo::ForEach( Sorted, [&LayoutDesc] ( const FMergedBinding &InBinding ) noexcept
    {
        const ERenderShaderStage Stages = InBinding.bVertex and InBinding.bPixel
                                              ? ERenderShaderStage::AllGraphics
                                              : ( InBinding.bVertex ? ERenderShaderStage::Vertex : ERenderShaderStage::Pixel );
        LayoutDesc.Entries.push_back(
            { .Slot = InBinding.Slot, .Type = ERenderBindingType::CombinedTextureSampler, .Stages = Stages } );
    } );
    FString LayoutSignature;
    Algo::ForEach( LayoutDesc.Entries, [&LayoutSignature] ( const FRenderBindingLayoutDesc::FEntry &InEntry ) noexcept
    {
        LayoutSignature += ToString( static_cast<UInt64>( InEntry.Slot ) );
        LayoutSignature += ':';
        LayoutSignature += ToString( static_cast<UInt64>( InEntry.Stages ) );
        LayoutSignature += ';';
    } );

    LUMEN_EXPECT( BindingLayout, InHost.CreateBindingLayout( LayoutDesc ) );

    FRenderPipelineLayoutDesc PipelineLayoutDesc;
    PipelineLayoutDesc.BindingLayouts.push_back( BindingLayout );
    if ( ConstantBytes > 0U )
    {
        PipelineLayoutDesc.InlineConstants.push_back(
            { .Offset = 0U, .Size = ConstantBytes, .Stages = ERenderShaderStage::AllGraphics } );
    }
    LUMEN_EXPECT( PipelineLayout, InHost.CreatePipelineLayout( PipelineLayoutDesc ) );

    FRenderGraphicsPipelineDesc PipelineDesc;
    PipelineDesc.VertexShader = VertexShader;
    PipelineDesc.PixelShader  = PixelShader;
    PipelineDesc.Layout       = PipelineLayout;
    PipelineDesc.Topology     = ERenderPrimitiveTopology::TriangleList;
    PipelineDesc.ColorFormats.push_back( InProgram.TargetFormat );
    LUMEN_EXPECT( Pipeline, InHost.CreateGraphicsPipeline( PipelineDesc ) );

    OutAssembled.VertexShader  = VertexShader;
    OutAssembled.PixelShader   = PixelShader;
    OutAssembled.BindingLayout = BindingLayout;
    OutAssembled.Pipeline      = Pipeline;
    OutAssembled.SlotCount     = SlotCount;
    OutAssembled.ConstantBytes = ConstantBytes;
    OutAssembled.LayoutKey     = FHash::StringHash( LayoutSignature );
    return {};
}

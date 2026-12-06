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

/* */

/** @brief Builds the Renderer description shared by both program stages. */
Lumen::FRenderShaderDesc MakeShaderDesc ( const Lumen::FShaderCompileOutput &InOutput, const Lumen::ERenderShaderStage InStage )
{
    Lumen::FRenderShaderDesc Desc;
    Desc.Stage               = InStage;
    Desc.Format              = InOutput.Format;
    Desc.EntryPoint          = InOutput.EntryPoint;
    Desc.Bytecode            = Lumen::TSpan<const Lumen::Byte>( InOutput.Code.data(), InOutput.Code.size() );
    Desc.InlineConstantBytes = InOutput.ResourceTable.InlineConstantBytes;
    return Desc;
}

/* */

/** @brief Merges one stage's reflected bindings by slot. */
void MergeBindings ( Lumen::TMap<Lumen::UInt32, FMergedBinding> &InOutMerged,
                     const Lumen::TVector<Lumen::FShaderResourceBinding> &InBindings,
                     const Lumen::ERenderShaderStage InStage )
{
    Lumen::Algo::ForEach( InBindings, [&InOutMerged, InStage] ( const Lumen::FShaderResourceBinding &InBinding )
    {
        FMergedBinding &Entry = InOutMerged[InBinding.Slot];
        Entry.Slot            = InBinding.Slot;
        Entry.bVertex         = Entry.bVertex or InStage == Lumen::ERenderShaderStage::Vertex;
        Entry.bPixel          = Entry.bPixel or InStage == Lumen::ERenderShaderStage::Pixel;
        Entry.Name            = InBinding.Name;
    } );
}

/* */

void SortMergedBindings ( Lumen::TMap<Lumen::UInt32, FMergedBinding> &InOutMerged, Lumen::TVector<FMergedBinding> &OutSorted )
{
    Lumen::Algo::ForEach( InOutMerged, [&OutSorted] ( const auto &InEntry )
    {
        OutSorted.push_back( InEntry.second );
    } );
    Lumen::Algo::Sort( OutSorted, [] ( const FMergedBinding &InLeft, const FMergedBinding &InRight )
    {
        return InLeft.Slot < InRight.Slot;
    } );
}

/* */

void PopulateBindingLayout ( const Lumen::FRenderBindingLayoutDesc &InLayoutDesc, Lumen::FString &OutLayoutSignature )
{
    Lumen::Algo::ForEach( InLayoutDesc.Entries, [&OutLayoutSignature] ( const Lumen::FRenderBindingLayoutDesc::FEntry &InEntry )
    {
        OutLayoutSignature += Lumen::ToString( static_cast<Lumen::UInt64>( InEntry.Slot ) );
        OutLayoutSignature += ':';
        OutLayoutSignature += Lumen::ToString( static_cast<Lumen::UInt64>( InEntry.Stages ) );
        OutLayoutSignature += ';';
    } );
}

/* */

void PopulatePipelineLayout ( const Lumen::UInt32 ConstantBytes,
                              const Lumen::FRenderBindingLayoutRef &BindingLayout,
                              Lumen::FRenderPipelineLayoutDesc &OutLayoutDesc )
{
    OutLayoutDesc.BindingLayouts.push_back( BindingLayout );
    if ( ConstantBytes > 0U )
    {
        OutLayoutDesc.InlineConstants.push_back(
            { .Offset = 0U, .Size = ConstantBytes, .Stages = Lumen::ERenderShaderStage::AllGraphics } );
    }
}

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
        return MakeRenderInvalidDesc( "Vertex and pixel inline constant blocks differ." );
    }

    /**
     * INFO: Compute the maximum constant byte size.
     */

    const UInt32 ConstantBytes = VertexConstantBytes > PixelConstantBytes ? VertexConstantBytes : PixelConstantBytes;

    LUMEN_EXPECT( VertexShader, InHost.CreateShader( MakeShaderDesc( InVertex, ERenderShaderStage::Vertex ) ) );
    LUMEN_EXPECT( PixelShader, InHost.CreateShader( MakeShaderDesc( InPixel, ERenderShaderStage::Pixel ) ) );

    /**
     * INFO: Merge the vertex and pixel bindings into a single map.
     */

    TMap<UInt32, FMergedBinding> Merged;
    MergeBindings( Merged, InVertex.ResourceTable.Bindings, ERenderShaderStage::Vertex );
    MergeBindings( Merged, InPixel.ResourceTable.Bindings, ERenderShaderStage::Pixel );

    /**
     * INFO: Sort the merged bindings by slot.
     */

    TVector<FMergedBinding> Sorted;
    Sorted.reserve( Merged.size() );
    SortMergedBindings( Merged, Sorted );

    /**
     * INFO: If Slot[Index] is not Index then either a Slot is missing or duplicated.
     */

    for ( USize Index = 0U; Index < Sorted.size(); ++Index )
    {
        if ( Sorted[Index].Slot != Index )
        {
            return MakeRenderInvalidDesc( "Reflected binding slots must be contiguous." );
        }
    }

    const UInt32 SlotCount = static_cast<UInt32>( Sorted.size() );

    FRenderBindingLayoutDesc LayoutDesc;

    /**
     * INFO: Populate the binding layout descriptor from the sorted bindings.
     */

    FString LayoutSignature;
    PopulateBindingLayout( LayoutDesc, LayoutSignature );

    LUMEN_EXPECT( BindingLayout, InHost.CreateBindingLayout( LayoutDesc ) );

    /**
     * INFO: Populate the pipeline layout descriptor.
     */

    FRenderPipelineLayoutDesc PipelineLayoutDesc;
    PopulatePipelineLayout( ConstantBytes, BindingLayout, PipelineLayoutDesc );
    LUMEN_EXPECT( PipelineLayout, InHost.CreatePipelineLayout( PipelineLayoutDesc ) );

    /**
     * INFO: Populate the graphics pipeline descriptor.
     */

    FRenderGraphicsPipelineDesc PipelineDesc;
    PipelineDesc.VertexShader = VertexShader;
    PipelineDesc.PixelShader  = PixelShader;
    PipelineDesc.Layout       = PipelineLayout;
    PipelineDesc.Topology     = ERenderPrimitiveTopology::TriangleList;
    PipelineDesc.ColorFormats.push_back( InProgram.TargetFormat );
    LUMEN_EXPECT( Pipeline, InHost.CreateGraphicsPipeline( PipelineDesc ) );

    /**
     * INFO: Populate the assembled program output.
     */

    OutAssembled.VertexShader  = VertexShader;
    OutAssembled.PixelShader   = PixelShader;
    OutAssembled.BindingLayout = BindingLayout;
    OutAssembled.Pipeline      = Pipeline;
    OutAssembled.SlotCount     = SlotCount;
    OutAssembled.ConstantBytes = ConstantBytes;
    OutAssembled.LayoutKey     = FHash::StringHash( LayoutSignature );
    return {};
}

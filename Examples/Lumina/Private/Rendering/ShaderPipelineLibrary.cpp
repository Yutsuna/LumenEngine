/**
 * @file ShaderPipelineLibrary.cpp
 * @brief Implements Lumina shader loading and pipeline compilation.
 */

#include <LuminaError.hpp>

#include <Rendering/CameraAccumulationState.hpp>
#include <Rendering/ShaderPipelineLibrary.hpp>

#include <Filesystem/File.hpp>

namespace
{

/**
 * @brief Loads one shader source from the example's shader directory.
 * @param InFilename Shader file name.
 * @return Shader source text or a Lumina render failure.
 */
Lumen::TExpected<Lumen::FString, Lumen::FRenderExtensionError> LoadShader ( const Lumen::FStringView InFilename ) noexcept
{
    constexpr const Lumen::AnsiChar *Roots[] = {
        "Examples/Lumina/Shaders",       "../Examples/Lumina/Shaders",
        "../../Examples/Lumina/Shaders", "../../../Examples/Lumina/Shaders",
#if defined( LUMINA_SHADER_INSTALL_DIR )
        LUMINA_SHADER_INSTALL_DIR,
#endif
    };
    const Lumen::FString Filename( InFilename );
    for ( const Lumen::AnsiChar *const Root : Roots )
    {
        const Lumen::Filesystem::FPath Path = Lumen::Filesystem::FPath( Root ) / Filename;
        if ( Lumen::Filesystem::FFile::Exists( Path ) )
        {
            auto Source = Lumen::Filesystem::FFile::ReadAllText( Path );
            if ( not Source )
            {
                return Lumen::MakeUnexpected( Lumen::MakeRenderError( "Unable to read a Lumina shader source file." ) );
            }
            return std::move( *Source );
        }
    }
    return Lumen::MakeUnexpected( Lumen::MakeRenderError( "Lumina shader directory was not found." ) );
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderPipelineRef, Lumen::FRenderExtensionError>
Lumen::FShaderPipelineLibrary::CreatePipeline ( IRenderFeatureHost &InHost,
                                                const FString &InFragmentSource,
                                                const USize InInlineConstantBytes,
                                                FRenderBindingLayoutRef InBindingLayout,
                                                const ERenderFormat InTargetFormat ) noexcept
{
    FRenderShaderDesc PixelDesc;
    PixelDesc.Stage      = ERenderShaderStage::Pixel;
    PixelDesc.Format     = ERenderShaderFormat::Source;
    PixelDesc.EntryPoint = "main";
    PixelDesc.Bytecode = TSpan<const Byte>( reinterpret_cast<const Byte *>( InFragmentSource.data() ), InFragmentSource.size() );
    PixelDesc.InlineConstantBytes = InInlineConstantBytes;
    LUMEN_EXPECT( PixelShader, InHost.CreateShader( PixelDesc ) );

    FRenderPipelineLayoutDesc LayoutDesc;
    LayoutDesc.BindingLayouts.push_back( InBindingLayout );
    LayoutDesc.InlineConstants.push_back(
        { .Offset = 0U, .Size = static_cast<UInt32>( InInlineConstantBytes ), .Stages = ERenderShaderStage::AllGraphics } );
    LUMEN_EXPECT( Layout, InHost.CreatePipelineLayout( LayoutDesc ) );

    FRenderGraphicsPipelineDesc PipelineDesc;
    PipelineDesc.VertexShader = VertexShader;
    PipelineDesc.PixelShader  = PixelShader;
    PipelineDesc.Layout       = Layout;
    PipelineDesc.Topology     = ERenderPrimitiveTopology::TriangleList;
    PipelineDesc.ColorFormats.push_back( InTargetFormat );
    return InHost.CreateGraphicsPipeline( PipelineDesc );
}

Lumen::FRenderExtensionExpected Lumen::FShaderPipelineLibrary::Initialize ( IRenderFeatureHost &InHost ) noexcept
{
    LUMEN_EXPECT( LoadedVertex, LoadShader( "Fullscreen.vert" ) );
    LUMEN_EXPECT( LoadedPathTrace, LoadShader( "PathTrace.frag" ) );
    LUMEN_EXPECT( LoadedBloomExtract, LoadShader( "BloomExtract.frag" ) );
    LUMEN_EXPECT( LoadedBloomBlur, LoadShader( "BloomBlur.frag" ) );
    LUMEN_EXPECT( LoadedDisplay, LoadShader( "Display.frag" ) );
    VertexSource       = std::move( LoadedVertex );
    PathTraceSource    = std::move( LoadedPathTrace );
    BloomExtractSource = std::move( LoadedBloomExtract );
    BloomBlurSource    = std::move( LoadedBloomBlur );
    DisplaySource      = std::move( LoadedDisplay );

    FRenderShaderDesc VertexDesc;
    VertexDesc.Stage      = ERenderShaderStage::Vertex;
    VertexDesc.Format     = ERenderShaderFormat::Source;
    VertexDesc.EntryPoint = "main";
    VertexDesc.Bytecode   = TSpan<const Byte>( reinterpret_cast<const Byte *>( VertexSource.data() ), VertexSource.size() );
    LUMEN_EXPECT( CreatedVertexShader, InHost.CreateShader( VertexDesc ) );
    VertexShader = CreatedVertexShader;

    FRenderSamplerDesc SamplerDesc;
    SamplerDesc.MinFilter = ERenderFilter::Nearest;
    SamplerDesc.MagFilter = ERenderFilter::Nearest;
    SamplerDesc.MipFilter = ERenderFilter::Nearest;
    SamplerDesc.AddressU  = ERenderAddressMode::ClampToEdge;
    SamplerDesc.AddressV  = ERenderAddressMode::ClampToEdge;
    SamplerDesc.AddressW  = ERenderAddressMode::ClampToEdge;
    LUMEN_EXPECT( CreatedNearestSampler, InHost.CreateSampler( SamplerDesc ) );
    NearestSampler        = CreatedNearestSampler;
    SamplerDesc.MinFilter = ERenderFilter::Linear;
    SamplerDesc.MagFilter = ERenderFilter::Linear;
    SamplerDesc.MipFilter = ERenderFilter::Linear;
    LUMEN_EXPECT( CreatedLinearSampler, InHost.CreateSampler( SamplerDesc ) );
    LinearSampler = CreatedLinearSampler;

    FRenderBindingLayoutDesc OneTextureDesc;
    OneTextureDesc.Entries.push_back(
        { .Slot = 0U, .Type = ERenderBindingType::CombinedTextureSampler, .Stages = ERenderShaderStage::Pixel } );
    LUMEN_EXPECT( CreatedOneTextureLayout, InHost.CreateBindingLayout( OneTextureDesc ) );
    OneTextureLayout                        = CreatedOneTextureLayout;
    FRenderBindingLayoutDesc TwoTextureDesc = OneTextureDesc;
    TwoTextureDesc.Entries.push_back(
        { .Slot = 1U, .Type = ERenderBindingType::CombinedTextureSampler, .Stages = ERenderShaderStage::Pixel } );
    LUMEN_EXPECT( CreatedTwoTextureLayout, InHost.CreateBindingLayout( TwoTextureDesc ) );
    TwoTextureLayout = CreatedTwoTextureLayout;

    LUMEN_EXPECT( CreatedPathTrace, CreatePipeline( InHost, PathTraceSource, sizeof( FPathTraceConstants ), OneTextureLayout,
                                                    ERenderFormat::RGBA32Float ) );
    LUMEN_EXPECT( CreatedBloomExtract, CreatePipeline( InHost, BloomExtractSource, sizeof( FPostProcessConstants ),
                                                       OneTextureLayout, ERenderFormat::RGBA16Float ) );
    LUMEN_EXPECT( CreatedBloomBlur, CreatePipeline( InHost, BloomBlurSource, sizeof( FPostProcessConstants ), OneTextureLayout,
                                                    ERenderFormat::RGBA16Float ) );
    LUMEN_EXPECT( CreatedDisplay, CreatePipeline( InHost, DisplaySource, sizeof( FPostProcessConstants ), TwoTextureLayout,
                                                  ERenderFormat::RGBA8Unorm ) );
    PathTracePipeline    = CreatedPathTrace;
    BloomExtractPipeline = CreatedBloomExtract;
    BloomBlurPipeline    = CreatedBloomBlur;
    DisplayPipeline      = CreatedDisplay;
    return {};
}

/**
 * @file PathTracingPipelines.cpp
 * @brief Implements validation of the compiled path tracing stages and creation of their pipelines.
 */

#include <Renderer/PathTracing/PathTracingPipelines.hpp>

#include <RHI/Bindings/RHIBindingLayoutDesc.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Pipelines/RHIComputePipelineDesc.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPipelineLayoutDesc.hpp>
#include <RHI/Resources/RHISamplerDesc.hpp>
#include <RHI/Shaders/RHIShaderDesc.hpp>

#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>

#include <utility>

/**
 * Private
 */

namespace
{

Lumen::RHI::ERHIShaderFormat ToRHIShaderFormat ( const Lumen::ERenderShaderFormat InFormat ) noexcept
{
    switch ( InFormat )
    {
    case Lumen::ERenderShaderFormat::Source:
        return Lumen::RHI::ERHIShaderFormat::Source;
    case Lumen::ERenderShaderFormat::Bytecode:
        return Lumen::RHI::ERHIShaderFormat::PortableBytecode;
    case Lumen::ERenderShaderFormat::Null:
    default:
        return Lumen::RHI::ERHIShaderFormat::Null;
    }
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> ValidateShaderSet ( const Lumen::RHI::IRHIDevice &InDevice,
                                                                  const Lumen::FRenderPathTracingShaderSet &InShaders ) noexcept
{
    if ( not InShaders.IsComplete() ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                       "Path tracing pass requires its compiled vertex, present and kernel shaders." );
    }
    if ( InShaders.EntryPoint.empty() ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                       "Path tracing shaders require a valid entry point name." );
    }
    if ( InShaders.InlineConstantBytes < sizeof( Lumen::PathTracing::FPTFrameParams ) ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                       "Path tracing shader frame constant block is smaller than FPTFrameParams." );
    }
    if ( not InShaders.SceneBufferSlots.empty() and
         InShaders.SceneBufferSlots.size() != Lumen::PathTracing::SceneBufferSlotCount ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::InvalidDesc,
                                       "Path tracing shader set has an invalid scene storage buffer slot count." );
    }

    if ( not InDevice.GetCapabilities().Supports( ToRHIShaderFormat( InShaders.Format ) ) ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::CapabilityUnsupported,
                                       "Active RHI device does not support the path tracing shader format." );
    }
    if ( InDevice.GetLimits().MaxInlineConstantBytes < InShaders.InlineConstantBytes ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::CapabilityUnsupported,
                                       "Active RHI device cannot hold the path tracing frame constant block." );
    }
    return {};
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIShader>, Lumen::FRendererError>
CreateStageShader ( Lumen::RHI::IRHIDevice &InDevice,
                    const Lumen::FRenderPathTracingShaderSet &InShaders,
                    const Lumen::RHI::ERHIShaderStage InStage,
                    const Lumen::TVector<Lumen::Byte> &InBytecode ) noexcept
{
    Lumen::RHI::FRHIShaderReflection Reflection;
    Reflection.InlineConstantBytes = InShaders.InlineConstantBytes;

    const Lumen::RHI::FRHIShaderDesc Desc{
        .Bytecode   = { InBytecode.data(), InBytecode.size() },
        .Stage      = InStage,
        .EntryPoint = InShaders.EntryPoint,
        .Format     = ToRHIShaderFormat( InShaders.Format ),
        .Reflection = std::move( Reflection ),
    };
    LUMEN_EXPECT( Shader, InDevice.CreateShader( Desc ) );
    return Shader;
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIBindingLayout>, Lumen::FRendererError>
CreateSceneLayout ( Lumen::RHI::IRHIDevice &InDevice, const Lumen::TSpan<const Lumen::UInt32> InSlots ) noexcept
{
    Lumen::RHI::FRHIBindingLayoutDesc LayoutDesc;
    LayoutDesc.Entries.reserve( InSlots.size() );
    for ( const Lumen::UInt32 Slot : InSlots )
    {
        LayoutDesc.Entries.push_back( Lumen::RHI::FRHIBindingLayoutEntry{
            .Slot   = Slot,
            .Type   = Lumen::RHI::ERHIBindingType::ReadOnlyBuffer,
            .Count  = 1U,
            .Stages = Lumen::RHI::ERHIShaderStage::Compute,
        } );
    }
    LUMEN_EXPECT( Layout, InDevice.CreateBindingLayout( LayoutDesc ) );
    return Layout;
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHISampler>, Lumen::FRendererError>
CreateSampler ( Lumen::RHI::IRHIDevice &InDevice,
                const Lumen::RHI::ERHISamplerFilter InFilter,
                const Lumen::RHI::ERHISamplerAddressMode InAddressMode ) noexcept
{
    Lumen::RHI::FRHISamplerDesc SamplerDesc;
    SamplerDesc.MinFilter = InFilter;
    SamplerDesc.MagFilter = InFilter;
    SamplerDesc.MipFilter = Lumen::RHI::ERHISamplerFilter::Nearest;
    SamplerDesc.AddressU  = InAddressMode;
    SamplerDesc.AddressV  = InAddressMode;
    SamplerDesc.AddressW  = InAddressMode;
    LUMEN_EXPECT( Sampler, InDevice.CreateSampler( SamplerDesc ) );
    return Sampler;
}

/* */

Lumen::TExpected<Lumen::PathTracing::FPTTargetLayout, Lumen::FRendererError>
CreateTargetLayout ( Lumen::RHI::IRHIDevice &InDevice ) noexcept
{
    using Lumen::FRenderPathTracingShaderSet;

    Lumen::RHI::FRHIBindingLayoutDesc LayoutDesc;
    LayoutDesc.Entries.reserve( FRenderPathTracingShaderSet::SampledTextureCount +
                                FRenderPathTracingShaderSet::StorageImageCount );
    for ( Lumen::UInt32 Unit = 0U; Unit < FRenderPathTracingShaderSet::SampledTextureCount; ++Unit )
    {
        LayoutDesc.Entries.push_back( Lumen::RHI::FRHIBindingLayoutEntry{
            .Slot   = Lumen::PathTracing::FirstTextureSlot + Unit,
            .Type   = Lumen::RHI::ERHIBindingType::CombinedTextureSampler,
            .Count  = 1U,
            .Stages = Lumen::RHI::ERHIShaderStage::Compute | Lumen::RHI::ERHIShaderStage::Pixel,
        } );
    }
    for ( Lumen::UInt32 Unit = 0U; Unit < FRenderPathTracingShaderSet::StorageImageCount; ++Unit )
    {
        LayoutDesc.Entries.push_back( Lumen::RHI::FRHIBindingLayoutEntry{
            .Slot   = Lumen::PathTracing::FirstImageSlot + Unit,
            .Type   = Lumen::RHI::ERHIBindingType::StorageTexture,
            .Count  = 1U,
            .Stages = Lumen::RHI::ERHIShaderStage::Compute,
        } );
    }
    LUMEN_EXPECT( BindingLayout, InDevice.CreateBindingLayout( LayoutDesc ) );
    LUMEN_EXPECT( Nearest, CreateSampler( InDevice, Lumen::RHI::ERHISamplerFilter::Nearest,
                                          Lumen::RHI::ERHISamplerAddressMode::ClampToEdge ) );
    LUMEN_EXPECT( Repeat,
                  CreateSampler( InDevice, Lumen::RHI::ERHISamplerFilter::Linear, Lumen::RHI::ERHISamplerAddressMode::Repeat ) );
    return Lumen::PathTracing::FPTTargetLayout{
        .BindingLayout  = std::move( BindingLayout ),
        .NearestSampler = std::move( Nearest ),
        .RepeatSampler  = std::move( Repeat ),
    };
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIPipeline>, Lumen::FRendererError>
CreatePresentPipeline ( Lumen::RHI::IRHIDevice &InDevice,
                        const Lumen::FRenderPathTracingShaderSet &InShaders,
                        const Lumen::TSharedRef<Lumen::RHI::IRHIPipelineLayout> &InLayout ) noexcept
{
    LUMEN_EXPECT( VertexShader,
                  CreateStageShader( InDevice, InShaders, Lumen::RHI::ERHIShaderStage::Vertex, InShaders.VertexBytecode ) );
    LUMEN_EXPECT( PixelShader,
                  CreateStageShader( InDevice, InShaders, Lumen::RHI::ERHIShaderStage::Pixel, InShaders.PresentPixelBytecode ) );

    Lumen::RHI::FRHIGraphicsPipelineDesc Desc;
    Desc.VertexShader         = std::move( VertexShader );
    Desc.PixelShader          = std::move( PixelShader );
    Desc.Layout               = InLayout;
    Desc.Topology             = Lumen::RHI::ERHIPrimitiveTopology::TriangleList;
    Desc.Rasterizer.Cull      = Lumen::RHI::ERHICullMode::None;
    Desc.Rasterizer.FrontFace = Lumen::RHI::ERHIFrontFace::CounterClockwise;
    Desc.ColorFormats.push_back( Lumen::RHI::ERHIFormat::RGBA8Unorm );

    LUMEN_EXPECT( Pipeline, InDevice.CreateGraphicsPipeline( Desc ) );
    return Pipeline;
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::PathTracing::FPTPipelines, Lumen::FRendererError> Lumen::PathTracing::FPTPipelines::Create (
    RHI::IRHIDevice &InDevice, const FRenderPathTracingShaderSet &InShaders, const TSpan<const UInt32> InSceneSlots ) noexcept
{
    LUMEN_TRY( ValidateShaderSet( InDevice, InShaders ) );

    LUMEN_EXPECT( Scene, CreateSceneLayout( InDevice, InSceneSlots ) );
    LUMEN_EXPECT( Targets, CreateTargetLayout( InDevice ) );

    /**
     * INFO: Create pipeline layout descriptor
     */

    RHI::FRHIPipelineLayoutDesc LayoutDesc;
    LayoutDesc.BindingLayouts.push_back( Scene );
    LayoutDesc.BindingLayouts.push_back( Targets.BindingLayout );
    LayoutDesc.InlineConstants.push_back( RHI::FRHIInlineConstantRange{
        .Offset = 0U,
        .Size   = InShaders.InlineConstantBytes,
        .Stages = FrameParamStages,
    } );
    LUMEN_EXPECT( PipelineLayout, InDevice.CreatePipelineLayout( LayoutDesc ) );

    /**
     * INFO: Pre allocate
     */

    TVector<TSharedRef<RHI::IRHIPipeline>> KernelPipelines;
    KernelPipelines.reserve( FRenderPathTracingShaderSet::KernelCount );

    /**
     * INFO: Populate kernel pipelines
     */

    for ( const TVector<Byte> &Bytecode : InShaders.KernelBytecode )
    {
        LUMEN_EXPECT( Shader, CreateStageShader( InDevice, InShaders, RHI::ERHIShaderStage::Compute, Bytecode ) );
        LUMEN_EXPECT( Pipeline, InDevice.CreateComputePipeline( { .Shader = Shader, .Layout = PipelineLayout } ) );
        KernelPipelines.push_back( std::move( Pipeline ) );
    }

    LUMEN_EXPECT( PresentPipeline, CreatePresentPipeline( InDevice, InShaders, PipelineLayout ) );

    return FPTPipelines( std::move( Scene ), std::move( Targets ), std::move( KernelPipelines ), std::move( PresentPipeline ) );
}

/**
 * Private
 */

Lumen::PathTracing::FPTPipelines::FPTPipelines ( TSharedRef<RHI::IRHIBindingLayout> InSceneLayout,
                                                 FPTTargetLayout InTargetLayout,
                                                 TVector<TSharedRef<RHI::IRHIPipeline>> InKernels,
                                                 TSharedRef<RHI::IRHIPipeline> InPresent ) noexcept
    : SceneLayout( std::move( InSceneLayout ) ), TargetLayout( std::move( InTargetLayout ) ), Kernels( std::move( InKernels ) ),
      Present( std::move( InPresent ) )
{
    /* */
}

/**
 * @file RasterPipelines.cpp
 * @brief Implements the creation of the raster pipelines.
 */

#include <Renderer/Raster/RasterPipelines.hpp>

#include <RHI/Bindings/RHIBindingLayoutDesc.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPipelineLayoutDesc.hpp>

#include <Renderer/Backend/RenderRHIConversion.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Frame/RenderAssetRegistry.hpp>
#include <Renderer/Frame/RenderSceneDepth.hpp>

#include <cstddef>
#include <utility>

/**
 * Private
 */

namespace
{

/** @brief Culling modes a surface material may ask for, in the order of ERenderCullMode. */
constexpr Lumen::ERenderCullMode SurfaceCullModes[] = { Lumen::ERenderCullMode::None, Lumen::ERenderCullMode::Front,
                                                        Lumen::ERenderCullMode::Back };

/* */

/**
 * @brief Pushes the casters of a shadow map away from the sun, in smallest depth steps and per unit of depth slope:
 *        the depth is reversed, so farther is negative.
 */
constexpr Lumen::Float32 ShadowDepthBiasConstant = -2.0F;
constexpr Lumen::Float32 ShadowDepthBiasSlope    = -2.0F;

/* */

/** @brief Vertex data a raster program reads. */
enum class ERasterVertexInput : Lumen::UInt8
{
    None,     /**< Fullscreen triangle built from the vertex index. */
    Position, /**< Geometry placed, not shaded. */
    Surface,  /**< Geometry placed and lit: position and normal. */
};

/* */

/** @brief State a raster program draws with, besides its stages. */
struct FRasterProgramState final
{
    /** Unknown for a program that only writes depth. */
    Lumen::RHI::ERHIFormat ColorFormat = Lumen::RHI::ERHIFormat::RGBA16Float;
    Lumen::FRenderDepthState Depth{};
    Lumen::FRenderRasterizerState Rasterizer{};
    ERasterVertexInput VertexInput = ERasterVertexInput::None;
};

/* */

FRasterProgramState GetProgramState ( const Lumen::ERenderRasterProgram InProgram ) noexcept
{
    switch ( InProgram )
    {
    case Lumen::ERenderRasterProgram::CloudNoise:
        return { .ColorFormat = Lumen::RHI::ERHIFormat::R8Unorm };
    case Lumen::ERenderRasterProgram::SkyIrradiance:
        return {};
    case Lumen::ERenderRasterProgram::Shadow:
        /**
         * INFO: Both sides cast. Without depth clipping, a caster between the sun and the near side of the cascade is
         *       flattened onto it and still hides what lies behind.
         */
        return { .ColorFormat = Lumen::RHI::ERHIFormat::Unknown,
                 .Depth       = Lumen::SceneDepthState,
                 .Rasterizer  = { .bDepthClip        = false,
                                  .DepthBiasConstant = ShadowDepthBiasConstant,
                                  .DepthBiasSlope    = ShadowDepthBiasSlope },
                 .VertexInput = ERasterVertexInput::Position };
    case Lumen::ERenderRasterProgram::Surface:
        return { .Depth = Lumen::SceneDepthState, .VertexInput = ERasterVertexInput::Surface };
    case Lumen::ERenderRasterProgram::Sky:
    {
        /** INFO: Tested on the far plane and never written: the sky only shows where no surface was drawn. */
        Lumen::FRenderDepthState Depth = Lumen::SceneDepthState;
        Depth.bWrite                   = false;
        return { .Depth = Depth };
    }
    default:
    {
        /** INFO: The display copies the scene depth along with its image. */
        Lumen::FRenderDepthState Depth = Lumen::SceneDepthState;
        Depth.Compare                  = Lumen::ERenderCompareFunction::Always;
        return { .ColorFormat = Lumen::RHI::ERHIFormat::RGBA8Unorm, .Depth = Depth };
    }
    }
}

/* */

Lumen::TExpected<Lumen::TSharedRef<Lumen::RHI::IRHIPipeline>, Lumen::FRendererError>
CreatePipeline ( Lumen::RHI::IRHIDevice &InDevice,
                 const Lumen::FRenderShaderSet &InShaders,
                 const Lumen::TSharedRef<Lumen::RHI::IRHIPipelineLayout> &InLayout,
                 const FRasterProgramState &InState ) noexcept
{
    LUMEN_EXPECT( VertexShader, Lumen::CreateRHIShader( InDevice, { .Stage               = Lumen::ERenderShaderStage::Vertex,
                                                                    .Format              = InShaders.Format,
                                                                    .EntryPoint          = InShaders.VertexEntryPoint,
                                                                    .Bytecode            = InShaders.VertexBytecode,
                                                                    .InlineConstantBytes = InShaders.InlineConstantBytes } ) );
    LUMEN_EXPECT( PixelShader, Lumen::CreateRHIShader( InDevice, { .Stage               = Lumen::ERenderShaderStage::Pixel,
                                                                   .Format              = InShaders.Format,
                                                                   .EntryPoint          = InShaders.PixelEntryPoint,
                                                                   .Bytecode            = InShaders.PixelBytecode,
                                                                   .InlineConstantBytes = InShaders.InlineConstantBytes } ) );

    Lumen::RHI::FRHIGraphicsPipelineDesc Desc;
    Desc.VertexShader = std::move( VertexShader );
    Desc.PixelShader  = std::move( PixelShader );
    Desc.Layout       = InLayout;
    Desc.Topology     = Lumen::RHI::ERHIPrimitiveTopology::TriangleList;
    LUMEN_EXPECT_INTO( Desc.Rasterizer, Lumen::ToRHI( InState.Rasterizer ) );
    if ( InState.ColorFormat != Lumen::RHI::ERHIFormat::Unknown )
    {
        Desc.ColorFormats.push_back( InState.ColorFormat );
    }
    LUMEN_EXPECT_INTO( Desc.DepthStencil, Lumen::ToRHI( InState.Depth ) );
    if ( InState.Depth.Format != Lumen::ERenderFormat::Unknown )
    {
        LUMEN_EXPECT_INTO( Desc.DepthStencilFormat, Lumen::ToRHI( InState.Depth.Format ) );
    }

    if ( InState.VertexInput != ERasterVertexInput::None )
    {
        using Vertex = Lumen::FRenderGeometryVertex;
        Desc.VertexLayout.Buffers.push_back( { .Slot   = 0U,
                                               .Stride = static_cast<Lumen::UInt32>( sizeof( Vertex ) ),
                                               .Rate   = Lumen::RHI::ERHIVertexInputRate::Vertex } );
        Desc.VertexLayout.Attributes.push_back( { .Location   = 0U,
                                                  .BufferSlot = 0U,
                                                  .Format     = Lumen::RHI::ERHIFormat::RGB32Float,
                                                  .Offset     = static_cast<Lumen::UInt32>( offsetof( Vertex, Position ) ) } );
        if ( InState.VertexInput == ERasterVertexInput::Surface )
        {
            Desc.VertexLayout.Attributes.push_back( { .Location   = 2U,
                                                      .BufferSlot = 0U,
                                                      .Format     = Lumen::RHI::ERHIFormat::RGB32Float,
                                                      .Offset     = static_cast<Lumen::UInt32>( offsetof( Vertex, Normal ) ) } );
        }
    }

    LUMEN_EXPECT( Pipeline, InDevice.CreateGraphicsPipeline( Desc ) );
    return Pipeline;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> ValidateProgram ( const Lumen::RHI::IRHIDevice &InDevice,
                                                                const Lumen::FRenderShaderSet &InShaders,
                                                                const Lumen::FRenderRasterProgramContract &InContract ) noexcept
{
    LUMEN_EXPECT( ShaderFormat, Lumen::ToRHI( InShaders.Format ) );
    if ( not InDevice.GetCapabilities().Supports( ShaderFormat ) ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::CapabilityUnsupported,
                                       "Active RHI device does not support the raster shader format." );
    }
    if ( InDevice.GetLimits().MaxInlineConstantBytes < InContract.InlineConstantBytes ) [[unlikely]]
    {
        return Lumen::RendererFailure( Lumen::ERendererError::CapabilityUnsupported,
                                       "Active RHI device cannot hold the raster frame constant block." );
    }
    return {};
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::Raster::FRasterPipelines, Lumen::FRendererError>
Lumen::Raster::FRasterPipelines::Create ( RHI::IRHIDevice &InDevice, const FRenderRasterShaderSet &InShaders ) noexcept
{
    if ( not InShaders.IsComplete() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Raster pass requires the stages of every raster program." );
    }

    FRasterPipelines Result;
    for ( USize Index = 0ULL; Index < FRenderRasterShaderSet::ProgramCount; ++Index )
    {
        const ERenderRasterProgram Program           = static_cast<ERenderRasterProgram>( Index );
        const FRenderShaderSet &Shaders              = InShaders.Programs[Index];
        const FRenderRasterProgramContract &Contract = FRenderRasterShaderSet::ProgramContracts[Index];
        LUMEN_TRY( ValidateProgram( InDevice, Shaders, Contract ) );

        RHI::FRHIPipelineLayoutDesc LayoutDesc;
        TOptional<TSharedRef<RHI::IRHIBindingLayout>> Bindings;
        if ( Contract.SampledTextureCount > 0U )
        {
            RHI::FRHIBindingLayoutDesc BindingDesc;
            for ( UInt32 Unit = 0U; Unit < Contract.SampledTextureCount; ++Unit )
            {
                BindingDesc.Entries.push_back( RHI::FRHIBindingLayoutEntry{
                    .Slot   = Unit,
                    .Type   = RHI::ERHIBindingType::CombinedTextureSampler,
                    .Count  = 1U,
                    .Stages = RHI::ERHIShaderStage::Pixel,
                } );
            }
            LUMEN_EXPECT( Created, InDevice.CreateBindingLayout( BindingDesc ) );
            LayoutDesc.BindingLayouts.push_back( Created );
            Bindings.Emplace( std::move( Created ) );
        }
        LayoutDesc.InlineConstants.push_back( RHI::FRHIInlineConstantRange{
            .Offset = 0U,
            .Size   = Contract.InlineConstantBytes,
            .Stages = RHI::ERHIShaderStage::AllGraphics,
        } );
        LUMEN_EXPECT( Layout, InDevice.CreatePipelineLayout( LayoutDesc ) );
        Result.BindingLayouts.push_back( std::move( Bindings ) );

        FRasterProgramState State = GetProgramState( Program );
        TOptional<TSharedRef<RHI::IRHIPipeline>> Pipeline;
        if ( Program == ERenderRasterProgram::Surface )
        {
            for ( const ERenderCullMode Cull : SurfaceCullModes )
            {
                State.Rasterizer.Cull = Cull;
                LUMEN_EXPECT( Created, CreatePipeline( InDevice, Shaders, Layout, State ) );
                Result.SurfacePipelines.push_back( std::move( Created ) );
            }
        }
        else
        {
            LUMEN_EXPECT( Created, CreatePipeline( InDevice, Shaders, Layout, State ) );
            Pipeline.Emplace( std::move( Created ) );
        }
        Result.Pipelines.push_back( std::move( Pipeline ) );
    }
    return Result;
}

/* */

const Lumen::TSharedRef<Lumen::RHI::IRHIPipeline> &
Lumen::Raster::FRasterPipelines::Get ( const ERenderRasterProgram InProgram ) const noexcept
{
    return *Pipelines[static_cast<USize>( InProgram )];
}

/* */

const Lumen::TSharedRef<Lumen::RHI::IRHIPipeline> &
Lumen::Raster::FRasterPipelines::GetSurface ( const ERenderCullMode InCull ) const noexcept
{
    return SurfacePipelines[static_cast<USize>( InCull )];
}

/* */

const Lumen::TSharedRef<Lumen::RHI::IRHIBindingLayout> &
Lumen::Raster::FRasterPipelines::GetBindingLayout ( const ERenderRasterProgram InProgram ) const noexcept
{
    return *BindingLayouts[static_cast<USize>( InProgram )];
}

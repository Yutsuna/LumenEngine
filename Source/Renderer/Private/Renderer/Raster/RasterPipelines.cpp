/**
 * @file RasterPipelines.cpp
 * @brief Implements the creation of the raster pipelines.
 */

#include <Renderer/Raster/RasterPipelines.hpp>

#include <Memory/Span.hpp>
#include <RHI/Bindings/RHIBindingLayoutDesc.hpp>
#include <RHI/Device/IRHIDevice.hpp>
#include <RHI/Pipelines/RHIGraphicsPipelineDesc.hpp>
#include <RHI/Pipelines/RHIPipelineLayoutDesc.hpp>

#include <Renderer/Backend/RenderRHIConversion.hpp>
#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Frame/RenderAssetRegistry.hpp>
#include <Renderer/Frame/RenderSceneDepth.hpp>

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

/** @brief Vertex data of a geometry that is placed, not shaded. */
constexpr Lumen::ERenderGeometryAttribute PlacedVertexInput[] = { Lumen::ERenderGeometryAttribute::Position };

/** @brief Vertex data of a geometry that is placed and lit. */
constexpr Lumen::ERenderGeometryAttribute SurfaceVertexInput[] = { Lumen::ERenderGeometryAttribute::Position,
                                                                   Lumen::ERenderGeometryAttribute::Normal };

/* */

/** @brief Who creates the pipeline of a raster program. */
enum class ERasterPipelineOwner : Lumen::UInt8
{
    Raster, /**< FRasterPipelines, once. */
    Scene,  /**< FScenePipelines, for each layout of the scene targets. */
    Filter, /**< The pass that filters the image of either technique, which creates its own layouts too. */
};

/* */

/** @brief State a raster program draws with, besides its stages. */
struct FRasterProgramState final
{
    /** Unknown for a program that only writes depth. */
    Lumen::RHI::ERHIFormat ColorFormat = Lumen::RHI::ERHIFormat::RGBA16Float;
    Lumen::FRenderDepthState Depth{};
    Lumen::FRenderRasterizerState Rasterizer{};
    Lumen::FRenderBlendState Blend{};         /**< Of the color output. */
    Lumen::FRenderBlendState VelocityBlend{}; /**< Of the screen motion. */
    /** Empty for the fullscreen triangle, built from the vertex index. */
    Lumen::TSpan<const Lumen::ERenderGeometryAttribute> VertexInput{};
    /** Format of the screen motion, the second color output; Unknown when it is not kept. */
    Lumen::RHI::ERHIFormat VelocityFormat = Lumen::RHI::ERHIFormat::Unknown;
    Lumen::RHI::ERHISampleCount Samples   = Lumen::RHI::ERHISampleCount::Count1;
    ERasterPipelineOwner Owner            = ERasterPipelineOwner::Raster;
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
                 .VertexInput = PlacedVertexInput };
    case Lumen::ERenderRasterProgram::Surface:
        return { .Depth = Lumen::SceneDepthState, .VertexInput = SurfaceVertexInput, .Owner = ERasterPipelineOwner::Scene };
    case Lumen::ERenderRasterProgram::EmitterLights:
        return { .ColorFormat = Lumen::RHI::ERHIFormat::RGBA32Float };
    case Lumen::ERenderRasterProgram::CloudShadow:
        return { .ColorFormat = Lumen::RHI::ERHIFormat::R16Float, .Blend = Lumen::FRenderBlendState::PremultipliedAlpha() };
    case Lumen::ERenderRasterProgram::Refraction:
        /**
         * INFO: Its pixel stage writes the far plane: the test then only passes where no opaque surface was drawn. The
         *       motion of the sky behind is the one already there.
         */
        return { .Depth         = Lumen::SceneDepthTestState,
                 .VelocityBlend = { .WriteMask = Lumen::ERenderColorWrite::None },
                 .VertexInput   = SurfaceVertexInput,
                 .Owner         = ERasterPipelineOwner::Scene };
    case Lumen::ERenderRasterProgram::Transmission:
        return { .Depth         = Lumen::SceneDepthTestState,
                 .Blend         = { .bEnabled         = true,
                                    .SourceColor      = Lumen::ERenderBlendFactor::DestinationColor,
                                    .DestinationColor = Lumen::ERenderBlendFactor::Zero },
                 .VelocityBlend = { .WriteMask = Lumen::ERenderColorWrite::None },
                 .VertexInput   = SurfaceVertexInput,
                 .Owner         = ERasterPipelineOwner::Scene };
    case Lumen::ERenderRasterProgram::Sky:
        /**
         * INFO: Drawn on the far plane: the sky only shows where no surface was drawn.
         */
        return { .Depth = Lumen::SceneDepthTestState, .Owner = ERasterPipelineOwner::Scene };
    case Lumen::ERenderRasterProgram::Taa:
        return {};
    case Lumen::ERenderRasterProgram::Fxaa:
        return { .ColorFormat = Lumen::RHI::ERHIFormat::RGBA8Unorm, .Owner = ERasterPipelineOwner::Filter };
    default:
    {
        /**
         * INFO: The display and the resolve of the samples copy the scene depth along with their image.
         */
        Lumen::FRenderDepthState Depth = Lumen::SceneDepthState;
        Depth.Compare                  = Lumen::ERenderCompareFunction::Always;
        return { .ColorFormat = InProgram == Lumen::ERenderRasterProgram::Display ? Lumen::RHI::ERHIFormat::RGBA8Unorm
                                                                                  : Lumen::RHI::ERHIFormat::RGBA16Float,
                 .Depth       = Depth };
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
    LUMEN_EXPECT( Stages, Lumen::CreateRHIGraphicsStages( InDevice, InShaders ) );

    Lumen::RHI::FRHIGraphicsPipelineDesc Desc;
    Desc.VertexShader = std::move( Stages.Vertex );
    Desc.PixelShader  = std::move( Stages.Pixel );
    Desc.Layout       = InLayout;
    Desc.VertexLayout = Lumen::MakeGeometryVertexLayout( InState.VertexInput );
    Desc.Topology     = Lumen::RHI::ERHIPrimitiveTopology::TriangleList;
    LUMEN_EXPECT_INTO( Desc.Rasterizer, Lumen::ToRHI( InState.Rasterizer ) );
    if ( InState.ColorFormat != Lumen::RHI::ERHIFormat::Unknown )
    {
        LUMEN_EXPECT( Blend, Lumen::ToRHI( InState.Blend ) );
        Desc.ColorFormats.push_back( InState.ColorFormat );
        Desc.Blend.Attachments.push_back( Blend );
    }
    if ( InState.VelocityFormat != Lumen::RHI::ERHIFormat::Unknown )
    {
        LUMEN_EXPECT( Blend, Lumen::ToRHI( InState.VelocityBlend ) );
        Desc.ColorFormats.push_back( InState.VelocityFormat );
        Desc.Blend.Attachments.push_back( Blend );
    }
    Desc.Multisample.Count = InState.Samples;
    LUMEN_EXPECT_INTO( Desc.DepthStencil, Lumen::ToRHI( InState.Depth ) );
    if ( InState.Depth.Format != Lumen::ERenderFormat::Unknown )
    {
        LUMEN_EXPECT_INTO( Desc.DepthStencilFormat, Lumen::ToRHI( InState.Depth.Format ) );
    }

    LUMEN_EXPECT( Pipeline, InDevice.CreateGraphicsPipeline( Desc ) );
    return Pipeline;
}

/* */

/**
 * @brief State of the depth of the surfaces alone, seen by the camera at one sample: the vertex program of the shadow
 *        maps, without their bias.
 */
FRasterProgramState GetSurfaceDepthState ( const Lumen::ERenderCullMode InCull ) noexcept
{
    return { .ColorFormat = Lumen::RHI::ERHIFormat::Unknown,
             .Depth       = Lumen::SceneDepthState,
             .Rasterizer  = { .Cull = InCull },
             .VertexInput = PlacedVertexInput };
}

/* */

/** @brief Layouts a program binds its textures and its frame block through. */
struct FRasterProgramLayout final
{
    Lumen::TOptional<Lumen::TSharedRef<Lumen::RHI::IRHIBindingLayout>> Bindings;
    Lumen::TSharedRef<Lumen::RHI::IRHIPipelineLayout> Pipeline;
};

/* */

Lumen::TExpected<FRasterProgramLayout, Lumen::FRendererError>
CreateProgramLayout ( Lumen::RHI::IRHIDevice &InDevice,
                      const Lumen::FRenderRasterShaderSet &InShaders,
                      const Lumen::ERenderRasterProgram InProgram ) noexcept
{
    const Lumen::USize Index                              = static_cast<Lumen::USize>( InProgram );
    const Lumen::FRenderRasterProgramContract &InContract = Lumen::FRenderRasterShaderSet::ProgramContracts[Index];
    LUMEN_TRY( Lumen::CheckShaderSupport( InDevice, InShaders.Programs[Index].Format, InContract.InlineConstantBytes,
                                          "raster programs" ) );

    Lumen::RHI::FRHIPipelineLayoutDesc LayoutDesc;
    Lumen::TOptional<Lumen::TSharedRef<Lumen::RHI::IRHIBindingLayout>> Bindings;
    if ( InContract.SampledTextureCount > 0U )
    {
        Lumen::RHI::FRHIBindingLayoutDesc BindingDesc;
        for ( Lumen::UInt32 Unit = 0U; Unit < InContract.SampledTextureCount; ++Unit )
        {
            BindingDesc.Entries.push_back( Lumen::RHI::FRHIBindingLayoutEntry{
                .Slot   = Unit,
                .Type   = Lumen::RHI::ERHIBindingType::CombinedTextureSampler,
                .Count  = 1U,
                .Stages = Lumen::RHI::ERHIShaderStage::Pixel,
            } );
        }
        LUMEN_EXPECT( Created, InDevice.CreateBindingLayout( BindingDesc ) );
        LayoutDesc.BindingLayouts.push_back( Created );
        Bindings.Emplace( std::move( Created ) );
    }
    LayoutDesc.InlineConstants.push_back( Lumen::RHI::FRHIInlineConstantRange{
        .Offset = 0U,
        .Size   = InContract.InlineConstantBytes,
        .Stages = Lumen::RHI::ERHIShaderStage::AllGraphics,
    } );
    LUMEN_EXPECT( Layout, InDevice.CreatePipelineLayout( LayoutDesc ) );
    return FRasterProgramLayout{ .Bindings = std::move( Bindings ), .Pipeline = std::move( Layout ) };
}

} // namespace

/**
 * Public
 */

Lumen::TExpected<Lumen::Raster::FFullscreenProgram, Lumen::FRendererError> Lumen::Raster::CreateFullscreenProgram (
    RHI::IRHIDevice &InDevice, const FRenderRasterShaderSet &InShaders, const ERenderRasterProgram InProgram ) noexcept
{
    LUMEN_EXPECT( Layout, CreateProgramLayout( InDevice, InShaders, InProgram ) );
    LUMEN_EXPECT( Pipeline, CreatePipeline( InDevice, InShaders.Programs[static_cast<USize>( InProgram )], Layout.Pipeline,
                                            GetProgramState( InProgram ) ) );
    return FFullscreenProgram{ .BindingLayout = std::move( Layout.Bindings ), .Pipeline = std::move( Pipeline ) };
}

/* */

Lumen::TExpected<Lumen::Raster::FRasterPipelines, Lumen::FRendererError>
Lumen::Raster::FRasterPipelines::Create ( RHI::IRHIDevice &InDevice, const FRenderRasterShaderSet &InShaders ) noexcept
{
    if ( not InShaders.IsComplete() ) [[unlikely]]
    {
        return RendererFailure( ERendererError::InvalidDesc, "Raster pass requires the stages of every raster program." );
    }

    FRasterPipelines Result;
    Result.Shaders = InShaders;
    for ( USize Index = 0ULL; Index < FRenderRasterShaderSet::ProgramCount; ++Index )
    {
        const ERenderRasterProgram Program = static_cast<ERenderRasterProgram>( Index );
        const FRasterProgramState State    = GetProgramState( Program );

        TOptional<TSharedRef<RHI::IRHIBindingLayout>> Bindings;
        TOptional<TSharedRef<RHI::IRHIPipelineLayout>> PipelineLayout;
        TOptional<TSharedRef<RHI::IRHIPipeline>> Pipeline;
        if ( State.Owner != ERasterPipelineOwner::Filter )
        {
            LUMEN_EXPECT( Layout, CreateProgramLayout( InDevice, InShaders, Program ) );
            if ( State.Owner == ERasterPipelineOwner::Raster )
            {
                LUMEN_EXPECT( Created, CreatePipeline( InDevice, InShaders.Programs[Index], Layout.Pipeline, State ) );
                Pipeline.Emplace( std::move( Created ) );
            }
            Bindings = std::move( Layout.Bindings );
            PipelineLayout.Emplace( std::move( Layout.Pipeline ) );
        }
        Result.BindingLayouts.push_back( std::move( Bindings ) );
        Result.PipelineLayouts.push_back( std::move( PipelineLayout ) );
        Result.Pipelines.push_back( std::move( Pipeline ) );
    }

    const USize Shadow = static_cast<USize>( ERenderRasterProgram::Shadow );
    for ( const ERenderCullMode Cull : SurfaceCullModes )
    {
        LUMEN_EXPECT( Created, CreatePipeline( InDevice, InShaders.Programs[Shadow], *Result.PipelineLayouts[Shadow],
                                               GetSurfaceDepthState( Cull ) ) );
        Result.SurfaceDepth.push_back( std::move( Created ) );
    }
    return Result;
}

/* */

Lumen::TExpected<Lumen::Raster::FScenePipelines, Lumen::FRendererError>
Lumen::Raster::FRasterPipelines::CreateScenePipelines ( RHI::IRHIDevice &InDevice, const FSceneLayout &InLayout ) const noexcept
{
    const auto CreateSceneProgram =
        [this, &InDevice, &InLayout] ( const ERenderRasterProgram InProgram, FRasterProgramState InState ) noexcept
    {
        const USize Index      = static_cast<USize>( InProgram );
        InState.Samples        = InLayout.Samples;
        InState.VelocityFormat = InLayout.bVelocity ? RHI::ERHIFormat::RG16Float : RHI::ERHIFormat::Unknown;
        return CreatePipeline( InDevice, Shaders.Programs[Index], *PipelineLayouts[Index], InState );
    };

    TVector<TSharedRef<RHI::IRHIPipeline>> Surface;
    FRasterProgramState SurfaceState = GetProgramState( ERenderRasterProgram::Surface );
    for ( const ERenderCullMode Cull : SurfaceCullModes )
    {
        SurfaceState.Rasterizer.Cull = Cull;
        LUMEN_EXPECT( Created, CreateSceneProgram( ERenderRasterProgram::Surface, SurfaceState ) );
        Surface.push_back( std::move( Created ) );
    }
    LUMEN_EXPECT( Sky, CreateSceneProgram( ERenderRasterProgram::Sky, GetProgramState( ERenderRasterProgram::Sky ) ) );
    /**
     * INFO: A glass surface adds what it sends over what it let through: the surface program, without writing depth. The
     *       motion stays the one of what lies behind, like the depth: TAA reprojects what is seen through the glass.
     */
    FRasterProgramState ReflectionState = GetProgramState( ERenderRasterProgram::Surface );
    ReflectionState.Depth               = SceneDepthTestState;
    ReflectionState.Blend               = FRenderBlendState::Additive();
    ReflectionState.VelocityBlend       = { .WriteMask = ERenderColorWrite::None };

    TVector<FGlassPipelines> Glass;
    for ( const ERenderCullMode Cull : SurfaceCullModes )
    {
        const auto CreateCulled =
            [&CreateSceneProgram, Cull] ( const ERenderRasterProgram InProgram, FRasterProgramState InState ) noexcept
        {
            InState.Rasterizer.Cull = Cull;
            return CreateSceneProgram( InProgram, InState );
        };
        LUMEN_EXPECT( Refraction,
                      CreateCulled( ERenderRasterProgram::Refraction, GetProgramState( ERenderRasterProgram::Refraction ) ) );
        LUMEN_EXPECT( Transmission,
                      CreateCulled( ERenderRasterProgram::Transmission, GetProgramState( ERenderRasterProgram::Transmission ) ) );
        LUMEN_EXPECT( Reflection, CreateCulled( ERenderRasterProgram::Surface, ReflectionState ) );
        Glass.push_back( FGlassPipelines{ .Refraction   = std::move( Refraction ),
                                          .Transmission = std::move( Transmission ),
                                          .Reflection   = std::move( Reflection ) } );
    }
    return FScenePipelines{
        .Layout = InLayout, .Surface = std::move( Surface ), .Sky = std::move( Sky ), .Glass = std::move( Glass ) };
}

/* */

const Lumen::TSharedRef<Lumen::RHI::IRHIPipeline> &
Lumen::Raster::FRasterPipelines::Get ( const ERenderRasterProgram InProgram ) const noexcept
{
    return *Pipelines[static_cast<USize>( InProgram )];
}

/* */

const Lumen::TSharedRef<Lumen::RHI::IRHIPipeline> &
Lumen::Raster::FRasterPipelines::GetSurfaceDepth ( const ERenderCullMode InCull ) const noexcept
{
    return SurfaceDepth[static_cast<USize>( InCull )];
}

/* */

const Lumen::TSharedRef<Lumen::RHI::IRHIBindingLayout> &
Lumen::Raster::FRasterPipelines::GetBindingLayout ( const ERenderRasterProgram InProgram ) const noexcept
{
    return *BindingLayouts[static_cast<USize>( InProgram )];
}

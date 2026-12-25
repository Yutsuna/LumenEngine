/**
 * @file RenderFxaaPass.cpp
 * @brief Implements the FXAA pass.
 */

#include <Renderer/Execution/RenderFxaaPass.hpp>

#include <Memory/Span.hpp>
#include <RHI/Commands/IRHICommandList.hpp>
#include <RHI/Device/IRHIDevice.hpp>

#include <Renderer/Execution/RenderErrorConversion.hpp>
#include <Renderer/Raster/RasterFrameParams.hpp>

#include <utility>

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderFxaaPass, Lumen::FRendererError>
Lumen::FRenderFxaaPass::Create ( RHI::IRHIDevice &InDevice, const FRenderRasterShaderSet &InShaders ) noexcept
{
    LUMEN_EXPECT( Program, Raster::CreateFullscreenProgram( InDevice, InShaders, ERenderRasterProgram::Fxaa ) );
    /**
     * INFO: The filter reads between pixels.
     */
    LUMEN_EXPECT( Linear,
                  CreatePassSampler( InDevice, RHI::ERHISamplerFilter::Linear, RHI::ERHISamplerAddressMode::ClampToEdge ) );
    return FRenderFxaaPass( std::move( Program ), std::move( Linear ) );
}

/* */

Lumen::TExpected<Lumen::FRenderFrameInput, Lumen::FRendererError>
Lumen::FRenderFxaaPass::Redirect ( RHI::IRHIDevice &InDevice, const FRenderFrameInput &InFrame ) noexcept
{
    if ( not Target or Target->Extent != InFrame.Extent )
    {
        LUMEN_EXPECT( Image,
                      FRenderPassTarget::Create( InDevice, MakeAttachmentDesc( InFrame.Extent, RHI::ERHIFormat::RGBA8Unorm ) ) );
        const RHI::FRHICombinedTextureSamplerBinding Textures[] = { { .View = *Image.View, .Sampler = Sampler } };
        LUMEN_EXPECT( Set, CreateTextureSet( InDevice, *Program.BindingLayout, Textures ) );
        Target.Emplace( FTarget{ .Image = std::move( Image ), .Set = std::move( Set ), .Extent = InFrame.Extent } );
    }

    FRenderFrameInput Redirected = InFrame;
    Redirected.Texture           = *Target->Image.Texture;
    Redirected.View              = *Target->Image.View;
    return Redirected;
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderFxaaPass::Record ( RHI::IRHICommandList &InCommandList,
                                                                               const FRenderFrameInput &InFrame,
                                                                               const FFxaaSettings &InSettings ) noexcept
{
    /**
     * INFO: The technique leaves its target in the common state, and finds it there again the next frame.
     */

    Transitions.Queue( Target->Image, RHI::ERHIResourceState::ShaderResource );
    LUMEN_TRY( Transitions.Record( InCommandList ) );

    LUMEN_EXPECT( Plan, BarrierCache.GetOrResolve( InFrame.Texture ) );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::BeforePass, InCommandList ) );

    Raster::FRasterFrameParams Params;
    Params.AntiAliasing.FxaaEdgeThreshold = InSettings.EdgeThreshold;
    Params.AntiAliasing.FxaaSubpixel      = InSettings.Subpixel;

    RenderingDesc.ColorAttachments.resize( 1ULL );
    SetRenderingTarget( RenderingDesc, InFrame.View, InFrame.Extent, InFrame.Clear );
    LUMEN_TRY( RecordFullscreenDraw( InCommandList, RenderingDesc, Program.Pipeline,
                                     TOptional<TSharedRef<RHI::IRHIBindingSet>>{ Target->Set }, AsBytes( &Params, 1ULL ) ) );
    LUMEN_TRY( RecordBarriers( *Plan, ERenderTransitionRecordPoint::AfterPass, InCommandList ) );

    Transitions.Queue( Target->Image, RHI::ERHIResourceState::Common );
    LUMEN_TRY( Transitions.Record( InCommandList ) );
    return {};
}

/* */

void Lumen::FRenderFxaaPass::Release () noexcept
{
    Target.Reset();
}

/**
 * Private
 */

Lumen::FRenderFxaaPass::FRenderFxaaPass ( Raster::FFullscreenProgram InProgram, TSharedRef<RHI::IRHISampler> InSampler ) noexcept
    : Program( std::move( InProgram ) ), Sampler( std::move( InSampler ) )
{
    /* */
}

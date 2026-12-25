/**
 * @file RenderFrameResources.cpp
 * @brief Composes the frame resources from the renderer description.
 */

#include <Renderer/Execution/RenderFrameResources.hpp>
#include <utility>

/**
 * Public
 */

Lumen::TExpected<Lumen::FRenderFrameResources, Lumen::FRendererError>
Lumen::CreateRenderFrameResources ( RHI::IRHIDevice &InDevice,
                                    const FRendererDesc &InDesc,
                                    const RHI::FRHIExtent3D &InExtent,
                                    const TSharedPtr<RHI::IRHISwapchain> &InSwapchain,
                                    const TOptional<Maths::FVec3f> &InInitialSkyOverride ) noexcept
{
    const Bool bPresentation           = FRenderFrameResources::IsPresentationEnabled( InSwapchain );
    const Bool bReadback               = FRenderFrameResources::IsReadbackEnabled( bPresentation, InDesc.Readback, InExtent );
    const Bool bPathTracing            = InDesc.Technique == ERenderTechnique::PathTracing;
    const ERenderTechniqueMask Allowed = ResolveAllowedTechniques( InDesc.AllowedTechniques, InDesc.Technique );

    /**
     * INFO: The forward pass is prepared whenever raster can ever be in effect, so switching back to it
     *       never rebuilds its pipelines; a path tracing only session still never constructs one.
     */

    const Bool bForwardPass =
        Contains( Allowed, ERenderTechnique::Raster ) and FRenderFrameResources::IsForwardPassEnabled( InDesc.Shaders );

    /**
     * INFO: The raster pass draws the Surface materials; it needs its programs and, like the forward pass, only exists
     *       where raster can be in effect.
     */

    const Bool bRasterPass = Contains( Allowed, ERenderTechnique::Raster ) and InDesc.RasterShaders.IsComplete();

    LUMEN_EXPECT( Channel, FRenderFrameChannel::Create( InDevice ) );
    LUMEN_EXPECT( Target, FRenderTarget::Create( InDevice, InExtent, bReadback ) );
    FRenderFrameResources Resources{ .Channel         = std::move( Channel ),
                                     .GpuTimer        = FRenderGpuTimer::Create( InDevice ),
                                     .Target          = std::move( Target ),
                                     .Presenter       = {},
                                     .Readback        = {},
                                     .ForwardPass     = {},
                                     .RasterPass      = {},
                                     .PathTracingPass = {},
                                     .FxaaPass        = {} };

    LUMEN_TRY(
        FRenderFrameResources::CreatePresenterIfNeeded( Resources.Presenter, InDevice, InSwapchain, InExtent, bPresentation ) );
    LUMEN_TRY(
        FRenderFrameResources::CreateForwardPassIfNeeded( Resources.ForwardPass, InDevice, InDesc.Shaders, bForwardPass ) );
    if ( bRasterPass )
    {
        LUMEN_EXPECT( RasterPass, FRenderRasterPass::Create( InDevice, InDesc.RasterShaders, InDesc.Settings, InExtent,
                                                             InInitialSkyOverride ) );
        Resources.RasterPass.Emplace( std::move( RasterPass ) );
    }
    if ( InDesc.RasterShaders.IsComplete() )
    {
        LUMEN_EXPECT( FxaaPass, FRenderFxaaPass::Create( InDevice, InDesc.RasterShaders ) );
        Resources.FxaaPass.Emplace( std::move( FxaaPass ) );
    }
    LUMEN_TRY( FRenderFrameResources::CreatePathTracingPassIfNeeded( Resources.PathTracingPass, InDevice, InDesc.Settings,
                                                                     InDesc.PathTracingShaders, InExtent, InInitialSkyOverride,
                                                                     bPathTracing ) );
    LUMEN_TRY(
        FRenderFrameResources::CreateReadbackIfNeeded( Resources.Readback, InDevice, InDesc.Readback.Capacity, bReadback ) );
    return Resources;
}

/**
 * Private
 */

Lumen::Bool Lumen::FRenderFrameResources::IsPresentationEnabled ( const TSharedPtr<RHI::IRHISwapchain> &InSwapchain ) noexcept
{
    return InSwapchain.IsValid();
}

/* */

Lumen::Bool Lumen::FRenderFrameResources::IsReadbackEnabled ( const Bool bInPresentation,
                                                              const FRenderFrameReadbackDesc &InReadbackDesc,
                                                              const RHI::FRHIExtent3D &InExtent ) noexcept
{
    return not bInPresentation and InReadbackDesc.Capacity > 0ULL and
           InReadbackDesc.Capacity >= static_cast<UInt64>( InExtent.Width ) * static_cast<UInt64>( InExtent.Height ) * 4ULL;
}

/* */

Lumen::Bool Lumen::FRenderFrameResources::IsForwardPassEnabled ( const FRenderShaderSet &InShaders ) noexcept
{
    return not InShaders.VertexBytecode.empty() and not InShaders.PixelBytecode.empty();
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderFrameResources::CreatePresenterIfNeeded ( TOptional<FRenderPresenter> &OutPresenter,
                                                        RHI::IRHIDevice &InDevice,
                                                        const TSharedPtr<RHI::IRHISwapchain> &InSwapchain,
                                                        const RHI::FRHIExtent3D &InExtent,
                                                        const Bool bInPresentation ) noexcept
{
    if ( not bInPresentation )
    {
        return {};
    }

    LUMEN_EXPECT( Presenter, FRenderPresenter::Create( InDevice, InSwapchain, InExtent ) );
    OutPresenter.Emplace( std::move( Presenter ) );
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderFrameResources::CreateForwardPassIfNeeded ( TOptional<FRenderForwardPass> &OutForwardPass,
                                                          RHI::IRHIDevice &InDevice,
                                                          const FRenderShaderSet &InShaders,
                                                          const Bool bInForwardPass ) noexcept
{
    if ( not bInForwardPass )
    {
        return {};
    }

    LUMEN_EXPECT( ForwardPass, FRenderForwardPass::Create( InDevice, InShaders ) );
    OutForwardPass.Emplace( std::move( ForwardPass ) );
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError>
Lumen::FRenderFrameResources::CreatePathTracingPassIfNeeded ( TOptional<FRenderPathTracingPass> &OutPathTracingPass,
                                                              RHI::IRHIDevice &InDevice,
                                                              const FRenderSettings &InSettings,
                                                              const FRenderPathTracingShaderSet &InShaders,
                                                              const RHI::FRHIExtent3D &InExtent,
                                                              const TOptional<Maths::FVec3f> &InInitialSkyOverride,
                                                              const Bool bInPathTracing ) noexcept
{
    if ( not bInPathTracing )
    {
        return {};
    }

    LUMEN_EXPECT( PathTracingPass,
                  FRenderPathTracingPass::Create( InDevice, InSettings, InShaders, InExtent, InInitialSkyOverride ) );
    OutPathTracingPass.Emplace( std::move( PathTracingPass ) );
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderFrameResources::CreateReadbackIfNeeded (
    TOptional<FRenderReadback> &OutReadback, RHI::IRHIDevice &InDevice, const UInt64 InCapacity, const Bool bInReadback ) noexcept
{
    if ( not bInReadback )
    {
        return {};
    }

    LUMEN_EXPECT( Readback, FRenderReadback::Create( InDevice, InCapacity ) );
    OutReadback.Emplace( std::move( Readback ) );
    return {};
}

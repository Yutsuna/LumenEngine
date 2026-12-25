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
    const ERenderTechniqueMask Allowed = ResolveAllowedTechniques( InDesc.AllowedTechniques, InDesc.Technique );

    /**
     * INFO: A frame shown on the screen is never read back; neither is one the requested capacity cannot hold.
     */

    const Bool bReadback =
        not InSwapchain.IsValid() and InDesc.Readback.Capacity > 0ULL and
        InDesc.Readback.Capacity >= static_cast<UInt64>( InExtent.Width ) * static_cast<UInt64>( InExtent.Height ) * 4ULL;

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

    if ( InSwapchain.IsValid() )
    {
        LUMEN_EXPECT( Presenter, FRenderPresenter::Create( InDevice, InSwapchain, InExtent ) );
        Resources.Presenter.Emplace( std::move( Presenter ) );
    }
    if ( bReadback )
    {
        LUMEN_EXPECT( Readback, FRenderReadback::Create( InDevice, InDesc.Readback.Capacity ) );
        Resources.Readback.Emplace( std::move( Readback ) );
    }

    /**
     * INFO: The passes raster needs are prepared whenever it can ever be in effect, so switching back to it never rebuilds
     *       their pipelines; a path tracing only session never constructs them.
     */

    const Bool bAllowsRaster = Contains( Allowed, ERenderTechnique::Raster );
    if ( bAllowsRaster and InDesc.Shaders.IsComplete() )
    {
        LUMEN_EXPECT( ForwardPass, FRenderForwardPass::Create( InDevice, InDesc.Shaders ) );
        Resources.ForwardPass.Emplace( std::move( ForwardPass ) );
    }
    if ( bAllowsRaster and InDesc.RasterShaders.IsComplete() )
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
    if ( InDesc.Technique == ERenderTechnique::PathTracing )
    {
        LUMEN_EXPECT( PathTracingPass, FRenderPathTracingPass::Create( InDevice, InDesc.Settings, InDesc.PathTracingShaders,
                                                                       InExtent, InInitialSkyOverride ) );
        Resources.PathTracingPass.Emplace( std::move( PathTracingPass ) );
    }
    return Resources;
}

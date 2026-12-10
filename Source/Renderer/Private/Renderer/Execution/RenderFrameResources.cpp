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
                                    const TSharedPtr<RHI::IRHISwapchain> &InSwapchain ) noexcept
{
    /**
     * INFO: Resolve the enabling conditions first; readback and the target copy usage depend on them.
     */

    const Bool bPresentation = FRenderFrameResources::IsPresentationEnabled( InSwapchain );
    const Bool bReadback     = FRenderFrameResources::IsReadbackEnabled( bPresentation, InDesc.Readback, InExtent );
    const Bool bForwardPass  = FRenderFrameResources::IsForwardPassEnabled( InDesc.Shaders );

    /**
     * INFO: Create the always-required channel and target before any optional component.
     */

    LUMEN_EXPECT( Channel, FRenderFrameChannel::Create( InDevice ) );
    LUMEN_EXPECT( Target, FRenderTarget::Create( InDevice, InExtent, bReadback ) );
    FRenderFrameResources Resources{
        .Channel = std::move( Channel ), .Target = std::move( Target ), .Presenter = {}, .Readback = {}, .ForwardPass = {} };

    /**
     * INFO: Fill each optional component only when its enabling condition holds.
     */

    LUMEN_TRY(
        FRenderFrameResources::CreatePresenterIfNeeded( Resources.Presenter, InDevice, InSwapchain, InExtent, bPresentation ) );
    LUMEN_TRY(
        FRenderFrameResources::CreateForwardPassIfNeeded( Resources.ForwardPass, InDevice, InDesc.Shaders, bForwardPass ) );
    LUMEN_TRY(
        FRenderFrameResources::CreateReadbackIfNeeded( Resources.Readback, InDevice, InDesc.Readback.Capacity, bReadback ) );
    return Resources;
}

/**
 * Private
 */

/* */

Lumen::Bool Lumen::FRenderFrameResources::IsPresentationEnabled ( const TSharedPtr<RHI::IRHISwapchain> &InSwapchain ) noexcept
{
    /**
     * INFO: Presentation is available exactly when a swapchain was provided.
     */

    return InSwapchain.IsValid();
}

/* */

Lumen::Bool Lumen::FRenderFrameResources::IsReadbackEnabled ( const Bool bInPresentation,
                                                              const FRenderFrameReadbackDesc &InReadbackDesc,
                                                              const RHI::FRHIExtent3D &InExtent ) noexcept
{
    /**
     * INFO: Readback needs headless mode plus capacity for every pixel of the frame.
     */

    return not bInPresentation and InReadbackDesc.Capacity > 0ULL and
           InReadbackDesc.Capacity >= static_cast<UInt64>( InExtent.Width ) * static_cast<UInt64>( InExtent.Height ) * 4ULL;
}

/* */

Lumen::Bool Lumen::FRenderFrameResources::IsForwardPassEnabled ( const FRenderShaderSet &InShaders ) noexcept
{
    /**
     * INFO: Both stages need bytecode for the eager default; without one, the frame loop
     *       initializes the pass lazily from the first registered material.
     */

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
    /**
     * INFO: Skip creation entirely when no swapchain enables presentation.
     */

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
    /**
     * INFO: Skip creation entirely when either shader stage is empty.
     */

    if ( not bInForwardPass )
    {
        return {};
    }

    LUMEN_EXPECT( ForwardPass, FRenderForwardPass::Create( InDevice, InShaders ) );
    OutForwardPass.Emplace( std::move( ForwardPass ) );
    return {};
}

/* */

Lumen::TExpected<void, Lumen::FRendererError> Lumen::FRenderFrameResources::CreateReadbackIfNeeded (
    TOptional<FRenderReadback> &OutReadback, RHI::IRHIDevice &InDevice, const UInt64 InCapacity, const Bool bInReadback ) noexcept
{
    /**
     * INFO: Skip creation entirely when presenting or when capacity cannot hold the frame.
     */

    if ( not bInReadback )
    {
        return {};
    }

    LUMEN_EXPECT( Readback, FRenderReadback::Create( InDevice, InCapacity ) );
    OutReadback.Emplace( std::move( Readback ) );
    return {};
}

/**
 * @file RenderFrameInput.inl
 * @brief Inline implementation of RenderFrameInput.
 */

#pragma once

#include <Renderer/Execution/RenderFrameInput.hpp>

/**
 * Public
 */

inline void Lumen::SetRenderingTarget ( RHI::FRHIRenderingDesc &OutDesc,
                                        const TSharedRef<RHI::IRHITextureView> &InView,
                                        const RHI::FRHIExtent3D &InExtent,
                                        const RHI::FRHIColorClearValue &InClear ) noexcept
{
    /**
     * INFO: Configures the render area and first color attachment to use the given view,
     *       clearing it to InClear and storing the rendered result.
     */

    OutDesc.Area = RHI::FRHIRect2D{ 0, 0, InExtent.Width, InExtent.Height };
    if ( OutDesc.ColorAttachments.empty() )
    {
        OutDesc.ColorAttachments.push_back( {} );
    }

    /**
     * INFO: Sets the rendering area and clears the color attachment.
     */

    RHI::FRHIRenderingAttachment &Attachment = OutDesc.ColorAttachments.front();
    Attachment.View                          = InView;
    Attachment.LoadOp                        = RHI::ERHIRenderingLoadOp::Clear;
    Attachment.StoreOp                       = RHI::ERHIRenderingStoreOp::Store;
    Attachment.ClearValue                    = InClear;
}

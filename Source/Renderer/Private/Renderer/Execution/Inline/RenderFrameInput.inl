/**
 * @file RenderFrameInput.inl
 * @brief Inline implementation of RenderFrameInput.
 */

#pragma once

#include <Renderer/Execution/RenderFrameInput.hpp>

/**
 * Public
 */

inline void Lumen::SetClearedAttachment ( RHI::FRHIRenderingAttachment &OutAttachment,
                                          const TSharedRef<RHI::IRHITextureView> &InView,
                                          const RHI::FRHIClearValue &InClear ) noexcept
{
    OutAttachment.View       = InView;
    OutAttachment.LoadOp     = RHI::ERHIRenderingLoadOp::Clear;
    OutAttachment.StoreOp    = RHI::ERHIRenderingStoreOp::Store;
    OutAttachment.ClearValue = InClear;
}

/* */

inline void Lumen::SetRenderingTarget ( RHI::FRHIRenderingDesc &OutDesc,
                                        const TSharedRef<RHI::IRHITextureView> &InView,
                                        const RHI::FRHIExtent3D &InExtent,
                                        const RHI::FRHIColorClearValue &InClear ) noexcept
{
    OutDesc.Area = RHI::FRHIRect2D{ 0, 0, InExtent.Width, InExtent.Height };
    OutDesc.ColorAttachments.resize( 1ULL );
    SetClearedAttachment( OutDesc.ColorAttachments.front(), InView, InClear );
}

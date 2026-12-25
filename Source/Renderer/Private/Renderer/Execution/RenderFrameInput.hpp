/**
 * @file RenderFrameInput.hpp
 * @brief Borrowed per-frame inputs shared by the frame loop and the recorders.
 */

#pragma once

#include <Memory/SharedPtr.hpp>
#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <Rendering/RenderSnapshotView.hpp>

namespace Lumen
{

/**
 * @struct FRenderFrameInput
 * @brief One frame's resolved target and clear value; valid only during the record call.
 */
struct FRenderFrameInput final
{
    const FRenderSnapshotView &Snapshot;
    TSharedRef<RHI::IRHITexture> Texture;
    TSharedRef<RHI::IRHITextureView> View;
    RHI::FRHIExtent3D Extent;
    RHI::FRHIColorClearValue Clear;
};

/** @brief Has an attachment cleared to InClear, and what is drawn into it kept. */
void SetClearedAttachment ( RHI::FRHIRenderingAttachment &OutAttachment,
                            const TSharedRef<RHI::IRHITextureView> &InView,
                            const RHI::FRHIClearValue &InClear ) noexcept;

/**
 * @brief Points a reusable rendering description at one color target, cleared, without reallocating attachments. The depth
 *        attachment stays as it is.
 */
void SetRenderingTarget ( RHI::FRHIRenderingDesc &OutDesc,
                          const TSharedRef<RHI::IRHITextureView> &InView,
                          const RHI::FRHIExtent3D &InExtent,
                          const RHI::FRHIColorClearValue &InClear ) noexcept;

} // namespace Lumen

#include "Inline/RenderFrameInput.inl"

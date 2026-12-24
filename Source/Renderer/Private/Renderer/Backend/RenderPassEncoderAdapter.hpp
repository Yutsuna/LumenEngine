/**
 * @file RenderPassEncoderAdapter.hpp
 * @brief Neutral pass encoder over the private command list.
 */

#pragma once

#include <RHI/Commands/IRHICommandList.hpp>
#include <Renderer/Execution/RenderFrameBuilder.hpp>

namespace Lumen
{

/**
 * @class FRenderPassEncoderAdapter
 * @brief Neutral pass encoder over the private command list.
 */
class FRenderPassEncoderAdapter final : public IRenderPassEncoder
{
public:

    explicit FRenderPassEncoderAdapter ( RHI::IRHICommandList &InCommandList ) noexcept;

public:

    /** @return Returns the underlying command list. */
    [[nodiscard]] RHI::IRHICommandList &GetCommandList () const noexcept;

    /** @brief Sets the pipeline for the pass encoder. */
    [[nodiscard]] FRenderExtensionExpected SetPipeline ( const FRenderPipelineRef &InPipeline ) noexcept override;

    /** @brief Binds a set to the pass encoder. */
    [[nodiscard]] FRenderExtensionExpected BindSet ( UInt32 InSlot, const FRenderBindingSetRef &InSet ) noexcept override;

    /** @brief Sets constants for the pass encoder. */
    [[nodiscard]] FRenderExtensionExpected
    SetConstants ( ERenderShaderStage InStage, UInt32 InOffset, TSpan<const Byte> InConstants ) noexcept override;

    /** @brief Draws instances of non-indexed primitives. */
    [[nodiscard]] FRenderExtensionExpected Draw ( UInt32 InVertexCount, UInt32 InInstanceCount ) noexcept override;

    /** @brief Binds the vertex buffer of one input rate. */
    [[nodiscard]] FRenderExtensionExpected
    SetVertexBuffer ( const FRenderBufferRef &InBuffer, USize InOffset, ERenderVertexInputRate InRate ) noexcept override;

    /** @brief Binds a UInt32 index buffer. */
    [[nodiscard]] FRenderExtensionExpected SetIndexBuffer ( const FRenderBufferRef &InBuffer, USize InOffset ) noexcept override;

    /** @brief Sets the dynamic scissor rectangle. */
    [[nodiscard]] FRenderExtensionExpected SetScissor ( const FRenderRect2D &InRect ) noexcept override;

    /** @brief Draws instances of indexed primitives. */
    [[nodiscard]] FRenderExtensionExpected
    DrawIndexed ( UInt32 InIndexCount, UInt32 InFirstIndex, Int32 InVertexOffset, UInt32 InInstanceCount ) noexcept override;

private:

    RHI::IRHICommandList &CommandList;
};

} // namespace Lumen

#include "Inline/RenderPassEncoderAdapter.inl"

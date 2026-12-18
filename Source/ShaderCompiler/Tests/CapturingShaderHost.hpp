/**
 * @file CapturingShaderHost.hpp
 * @brief Fake feature host recording the descriptions the program assembler builds.
 */

#pragma once

#include <Renderer/Execution/RenderFrameBuilder.hpp>

namespace Lumen
{

/**
 * @class FCapturingShaderHost
 * @brief Fake feature host recording the descriptions the program assembler builds.
 *
 * Defined in its own translation unit so the opaque objects it returns are
 * allocated outside the test translation units.
 */
class FCapturingShaderHost final : public IRenderFeatureHost
{
public:

    [[nodiscard]] const FRenderHostCapabilities &GetCapabilities () const noexcept override;

    [[nodiscard]] TRenderExtensionExpected<FRenderShaderRef> CreateShader ( const FRenderShaderDesc &InDesc ) noexcept override;

    [[nodiscard]] TRenderExtensionExpected<FRenderSamplerRef>
    CreateSampler ( const FRenderSamplerDesc &InDesc ) noexcept override;

    [[nodiscard]] TRenderExtensionExpected<FRenderBindingLayoutRef>
    CreateBindingLayout ( const FRenderBindingLayoutDesc &InDesc ) noexcept override;

    [[nodiscard]] TRenderExtensionExpected<FRenderPipelineLayoutRef>
    CreatePipelineLayout ( const FRenderPipelineLayoutDesc &InDesc ) noexcept override;

    [[nodiscard]] TRenderExtensionExpected<FRenderPipelineRef>
    CreateGraphicsPipeline ( const FRenderGraphicsPipelineDesc &InDesc ) noexcept override;

    [[nodiscard]] TRenderExtensionExpected<FRenderTextureRef>
    CreateTexture ( const FRenderTextureDesc &InDesc ) noexcept override;

    [[nodiscard]] TRenderExtensionExpected<FRenderBufferRef> CreateBuffer ( const FRenderBufferDesc &InDesc ) noexcept override;

    [[nodiscard]] FRenderExtensionExpected
    WriteBuffer ( const FRenderBufferRef &InBuffer, USize InOffset, TSpan<const Byte> InBytes ) noexcept override;

    [[nodiscard]] FRenderExtensionExpected WriteTexture ( const FRenderTextureRef &InTexture,
                                                          TSpan<const Byte> InTexels ) noexcept override;

    [[nodiscard]] TRenderExtensionExpected<FRenderTextureViewRef>
    CreateTextureView ( const FRenderTextureRef &InTexture ) noexcept override;

    [[nodiscard]] TRenderExtensionExpected<FRenderBindingSetRef>
    CreateBindingSet ( const FRenderBindingLayoutRef &InLayout ) noexcept override;

    [[nodiscard]] FRenderExtensionExpected WriteBindingSet ( const FRenderBindingSetRef &InSet,
                                                             TSpan<const FRenderBindingWrite> InWrites ) noexcept override;

    [[nodiscard]] TUniquePtr<IRenderFrameBuilder>
    CreateFrameBuilder ( const FRenderFrameCapacities &InCapacities ) noexcept override;

    FRenderHostCapabilities Capabilities;
    FRenderBindingLayoutDesc LastBindingLayoutDesc;
    FRenderPipelineLayoutDesc LastPipelineLayoutDesc;
    UInt32 ShaderCount     = 0U;
    UInt32 PipelineCount   = 0U;
    UInt32 BindingSetCount = 0U;
};

} // namespace Lumen

/**
 * @file ShaderPipelineLibrary.hpp
 * @brief Loads and compiles the shaders used by the Lumina path tracer.
 */

#pragma once

#include <Execution/RenderFeature.hpp>
#include <String/String.hpp>

namespace Lumen
{

/**
 * @class FShaderPipelineLibrary
 * @brief Owns shaders, samplers, binding layouts and the four Lumina pipelines.
 */
class FShaderPipelineLibrary final
{
public:

    /**
     * @brief Loads all shader sources and creates the neutral renderer resources.
     */
    [[nodiscard]] FRenderExtensionExpected Initialize ( IRenderFeatureHost &InHost ) noexcept;

    [[nodiscard]] const FRenderSamplerRef &GetNearestSampler () const noexcept
    {
        return NearestSampler;
    }

    [[nodiscard]] const FRenderSamplerRef &GetLinearSampler () const noexcept
    {
        return LinearSampler;
    }

    [[nodiscard]] const FRenderBindingLayoutRef &GetOneTextureLayout () const noexcept
    {
        return OneTextureLayout;
    }

    [[nodiscard]] const FRenderBindingLayoutRef &GetTwoTextureLayout () const noexcept
    {
        return TwoTextureLayout;
    }

    [[nodiscard]] const FRenderPipelineRef &GetPathTracePipeline () const noexcept
    {
        return PathTracePipeline;
    }

    [[nodiscard]] const FRenderPipelineRef &GetBloomExtractPipeline () const noexcept
    {
        return BloomExtractPipeline;
    }

    [[nodiscard]] const FRenderPipelineRef &GetBloomBlurPipeline () const noexcept
    {
        return BloomBlurPipeline;
    }

    [[nodiscard]] const FRenderPipelineRef &GetDisplayPipeline () const noexcept
    {
        return DisplayPipeline;
    }

private:

    /**
     * @brief Creates one fullscreen graphics pipeline from a fragment shader source.
     * @param InHost Neutral resource factory.
     * @param InFragmentSource Fragment shader source code.
     * @param InInlineConstantBytes Size of the inline constant block in bytes.
     * @param InBindingLayout Binding layout used by the pipeline.
     * @param InTargetFormat Color attachment format.
     */
    [[nodiscard]] TExpected<FRenderPipelineRef, FRenderExtensionError> CreatePipeline ( IRenderFeatureHost &InHost,
                                                                                        const FString &InFragmentSource,
                                                                                        USize InInlineConstantBytes,
                                                                                        FRenderBindingLayoutRef InBindingLayout,
                                                                                        ERenderFormat InTargetFormat ) noexcept;

    [[nodiscard]] FRenderExtensionExpected LoadSources () noexcept;
    [[nodiscard]] FRenderExtensionExpected CreateVertexShader ( IRenderFeatureHost &InHost ) noexcept;
    [[nodiscard]] FRenderExtensionExpected CreateSamplers ( IRenderFeatureHost &InHost ) noexcept;
    [[nodiscard]] FRenderExtensionExpected CreateBindingLayouts ( IRenderFeatureHost &InHost ) noexcept;
    [[nodiscard]] FRenderExtensionExpected CreatePipelines ( IRenderFeatureHost &InHost ) noexcept;

private:

    FString VertexSource;
    FString PathTraceSource;
    FString BloomExtractSource;
    FString BloomBlurSource;
    FString DisplaySource;
    FRenderShaderRef VertexShader;
    FRenderSamplerRef NearestSampler;
    FRenderSamplerRef LinearSampler;
    FRenderBindingLayoutRef OneTextureLayout;
    FRenderBindingLayoutRef TwoTextureLayout;
    FRenderPipelineRef PathTracePipeline;
    FRenderPipelineRef BloomExtractPipeline;
    FRenderPipelineRef BloomBlurPipeline;
    FRenderPipelineRef DisplayPipeline;
};

} // namespace Lumen

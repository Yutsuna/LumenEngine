/**
 * @file FrameResources.hpp
 * @brief Ping-pong textures and binding sets of the Lumina frame graph.
 */

#pragma once

#include <Execution/RenderFeature.hpp>
#include <Rendering/ShaderPipelineLibrary.hpp>
#include <Templates/Array.hpp>

namespace Lumen
{

/**
 * @class FFrameResources
 * @brief Owns accumulation and bloom targets plus their binding sets.
 */
class FFrameResources final
{
public:

    /**
     * @brief Creates every texture, view and binding set for an extent.
     * @param InHost Neutral resource factory.
     * @param InLibrary Pipelines and layouts used to write the binding sets.
     * @param InExtent Scaled accumulation extent.
     */
    [[nodiscard]] FRenderExtensionExpected
    Initialize ( IRenderFeatureHost &InHost, const FShaderPipelineLibrary &InLibrary, const FRenderExtent3D &InExtent ) noexcept;

    /**
     * @brief Recreates frame resources when the scaled extent changed.
     * @param InHost Neutral resource factory.
     * @param InLibrary Pipelines and layouts used to write the binding sets.
     * @param InExtent New scaled accumulation extent.
     */
    [[nodiscard]] FRenderExtensionExpected
    Resize ( IRenderFeatureHost &InHost, const FShaderPipelineLibrary &InLibrary, const FRenderExtent3D &InExtent ) noexcept;

public:

    [[nodiscard]] const FRenderExtent3D &GetAccumulationExtent () const noexcept;
    [[nodiscard]] const FRenderExtent3D &GetBloomExtent () const noexcept;
    [[nodiscard]] const FRenderTextureRef &GetAccumulationTexture ( UInt32 InIndex ) const noexcept;
    [[nodiscard]] const FRenderTextureViewRef &GetAccumulationView ( UInt32 InIndex ) const noexcept;
    [[nodiscard]] const FRenderTextureRef &GetBloomTexture ( UInt32 InIndex ) const noexcept;
    [[nodiscard]] const FRenderTextureViewRef &GetBloomView ( UInt32 InIndex ) const noexcept;
    [[nodiscard]] const FRenderBindingSetRef &GetPathTraceBinding ( UInt32 InIndex ) const noexcept;
    [[nodiscard]] const FRenderBindingSetRef &GetBloomExtractBinding ( UInt32 InIndex ) const noexcept;
    [[nodiscard]] const FRenderBindingSetRef &GetDisplayBinding ( UInt32 InIndex ) const noexcept;
    [[nodiscard]] const FRenderBindingSetRef &GetBlurHorizontalBinding () const noexcept;
    [[nodiscard]] const FRenderBindingSetRef &GetBlurVerticalBinding () const noexcept;

private:

    [[nodiscard]] FRenderExtensionExpected
    Create ( IRenderFeatureHost &InHost, const FShaderPipelineLibrary &InLibrary, const FRenderExtent3D &InExtent ) noexcept;

private:

    void Clear () noexcept;

    FRenderExtent3D AccumulationExtent{ .Width = 1U, .Height = 1U, .Depth = 1U };
    FRenderExtent3D BloomExtent{ .Width = 1U, .Height = 1U, .Depth = 1U };
    TArray<FRenderTextureRef, 2U> AccumulationTextures;
    TArray<FRenderTextureViewRef, 2U> AccumulationViews;
    TArray<FRenderTextureRef, 2U> BloomTextures;
    TArray<FRenderTextureViewRef, 2U> BloomViews;
    TArray<FRenderBindingSetRef, 2U> PathTraceBindings;
    TArray<FRenderBindingSetRef, 2U> BloomExtractBindings;
    TArray<FRenderBindingSetRef, 2U> DisplayBindings;
    FRenderBindingSetRef BlurHorizontalBinding;
    FRenderBindingSetRef BlurVerticalBinding;
};

} // namespace Lumen

/**
 * @file RenderFrameBuilderAdapter.hpp
 * @brief Adapter for the render frame builder.
 */

#pragma once

#include <Renderer/Backend/RenderFeatureHost.hpp>
#include <Renderer/Execution/RenderFrameBuilder.hpp>
#include <Renderer/Graph/RenderGraphBuilder.hpp>

namespace Lumen
{

/**
 * @class FRenderFrameBuilderAdapter
 * @brief Declarative frame graph over the private RHI render graph.
 */
class FRenderFrameBuilderAdapter final : public IRenderFrameBuilder
{
public:

    FRenderFrameBuilderAdapter ( FRenderFeatureHost &InHost, const FRenderFrameCapacities &InCapacities ) noexcept;

public:

    /** @brief Resets the frame builder state, clearing the graph and target. */
    void Reset () noexcept override;

    /** @brief Imports a texture into the frame graph. */
    [[nodiscard]] TRenderExtensionExpected<FRenderFrameResourceHandle>
    Import ( const FRenderTextureRef &InTexture ) noexcept override;

    /** @brief Sets the target texture for the frame builder. */
    [[nodiscard]] FRenderExtensionExpected SetTarget ( const FRenderTextureRef &InTexture ) noexcept override;

    /** @brief Adds a pass to the frame graph. */
    [[nodiscard]] TRenderExtensionExpected<FRenderFramePassHandle> AddPass ( Bool bHasSideEffects ) noexcept override;

    /** @brief Reads a resource from a pass. */
    [[nodiscard]] FRenderExtensionExpected Read ( const FRenderFramePassHandle InPass,
                                                  const FRenderFrameResourceHandle InResource,
                                                  const ERenderResourceState InState ) noexcept override;

    /** @brief Writes a resource to a pass. */
    [[nodiscard]] FRenderExtensionExpected Write ( const FRenderFramePassHandle InPass,
                                                   const FRenderFrameResourceHandle InResource,
                                                   const ERenderResourceState InState ) noexcept override;

    /** @brief Compiles the frame graph into a compiled frame. */
    [[nodiscard]] TUniquePtr<IRenderCompiledFrame> Compile () noexcept override;

private:

    friend class FRenderCompiledFrameAdapter;

    FRenderFeatureHost &Host;
    TOptional<FRenderGraphBuilder> Graph;
    TSharedPtr<FRenderTextureObject> Target;

    /** @brief Imported textures, with the state the graph leaves each in. */
    TVector<FRenderPendingState> Imports;
};

} // namespace Lumen

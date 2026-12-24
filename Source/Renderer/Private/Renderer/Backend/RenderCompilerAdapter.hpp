/**
 * @file RenderCompilerAdapter.hpp
 * @brief Adapter for the render compiler, providing a compiled frame implementation.
 */

#pragma once

#include <Renderer/Execution/RenderFrameBuilder.hpp>
#include <Renderer/Graph/RenderGraphContext.hpp>
#include <Templates/Optional.hpp>

#include <RHI/Commands/IRHICommandList.hpp>

namespace Lumen
{

class FRenderFeatureHost;
struct FRenderPendingState;
struct FRenderTransition;

/**
 * @class FRenderCompiledFrameAdapter
 * @brief Compiled frame that records one pass with private barrier bookkeeping.
 */
class FRenderCompiledFrameAdapter final : public IRenderCompiledFrame
{
public:

    FRenderCompiledFrameAdapter ( FRenderFeatureHost &InHost,
                                  TVector<FRenderPendingState> InImports,
                                  TSpan<const FRenderTransition> InTransitions,
                                  FRenderGraphContext &&InContext ) noexcept;

public:

    /** @brief Records a pass using the given encoder and returns a result. */
    [[nodiscard]] FRenderExtensionExpected RecordPass ( IRenderPassEncoder &InEncoder,
                                                        UInt32 InPassOrdinal,
                                                        const FRenderPipelineRef &InPipeline,
                                                        const TOptional<FRenderBindingSetRef> &InBindingSet,
                                                        const FRenderTextureViewRef &InTargetView,
                                                        const FRenderExtent3D &InTargetExtent,
                                                        TSpan<const Byte> InConstants ) noexcept override;

    /** @brief Records a pass whose draws are issued by a caller-provided body. */
    [[nodiscard]] FRenderExtensionExpected RecordPassScope ( IRenderPassEncoder &InEncoder,
                                                             UInt32 InPassOrdinal,
                                                             const FRenderTextureViewRef &InTargetView,
                                                             const FRenderExtent3D &InTargetExtent,
                                                             ERenderLoadOp InLoadOp,
                                                             const FRenderPassBody &InBody,
                                                             const TOptional<FRenderDepthAttachment> &InDepth ) noexcept override;

private:

    /** @brief Records the transitions for the given pass using the given command list. */
    [[nodiscard]] FRenderExtensionExpected RecordTransitions ( RHI::IRHICommandList &InCommandList,
                                                               ERenderTransitionRecordPoint InPoint,
                                                               UInt32 InPassOrdinal ) noexcept;

private:

    FRenderFeatureHost &Host;
    TVector<FRenderPendingState> Imports;
    TVector<FRenderTransition> Transitions;
    FRenderGraphContext Context;
};

} // namespace Lumen

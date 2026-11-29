/**
 * @file FrameGraph.hpp
 * @brief Declarative seven-pass frame graph of the Lumina path tracer.
 */

#pragma once

#include <Execution/RenderFeature.hpp>
#include <Execution/RenderFrameBuilder.hpp>
#include <Rendering/FrameResources.hpp>

namespace Lumen
{

/**
 * @class FFrameGraph
 * @brief Owns the frame builder and declares the Lumina post-processing graph.
 */
class FFrameGraph final
{
public:

    static constexpr UInt32 PathTracePass    = 0U;
    static constexpr UInt32 BloomExtractPass = 1U;
    static constexpr UInt32 BlurHorizontal1  = 2U;
    static constexpr UInt32 BlurVertical1    = 3U;
    static constexpr UInt32 BlurHorizontal2  = 4U;
    static constexpr UInt32 BlurVertical2    = 5U;
    static constexpr UInt32 DisplayPass      = 6U;
    static constexpr UInt32 PassCount        = 7U;

    /**
     * @brief Creates the declarative frame builder with its fixed capacities.
     */
    [[nodiscard]] FRenderExtensionExpected Initialize ( IRenderFeatureHost &InHost ) noexcept;

    /**
     * @brief Declares every pass and access, then compiles the frame.
     * @param InResources Frame resources to import.
     * @param InTarget Presentable target texture.
     * @param InReadIndex Ping-pong index of the accumulation read target.
     * @param InWriteIndex Ping-pong index of the accumulation write target.
     * @param OutCompiled Receives the compiled frame on success.
     */
    [[nodiscard]] FRenderExtensionExpected Declare ( const FFrameResources &InResources,
                                                     const FRenderTextureRef &InTarget,
                                                     UInt32 InReadIndex,
                                                     UInt32 InWriteIndex,
                                                     TUniquePtr<IRenderCompiledFrame> &OutCompiled ) noexcept;

private:

    TUniquePtr<IRenderFrameBuilder> Builder;
};

} // namespace Lumen

/**
 * @file PathTracerExtension.hpp
 * @brief Lumina's portable seven-pass path-tracing frame extension.
 */

#pragma once

#include <Execution/RenderFeature.hpp>
#include <Rendering/CameraAccumulationState.hpp>
#include <Rendering/FrameGraph.hpp>
#include <Rendering/FrameResources.hpp>
#include <Rendering/ShaderPipelineLibrary.hpp>

namespace Lumen
{

/**
 * @class FLuminaPathTracerExtension
 * @brief Coordinates shader, resource, graph and pass collaborators for one frame.
 * @details Each collaborator owns a single aspect of the seven-pass pipeline, keeping this
 *          class limited to initialization, resize and per-frame orchestration.
 */
class FLuminaPathTracerExtension final : public IRenderFeature
{
public:

    FLuminaPathTracerExtension () noexcept = default;

    [[nodiscard]] FRenderExtensionExpected Initialize ( IRenderFeatureHost &InHost,
                                                        const FRenderExtent3D &InExtent ) noexcept override;

    [[nodiscard]] FRenderExtensionExpected Resize ( const FRenderExtent3D &InExtent ) noexcept override;

    [[nodiscard]] FRenderExtensionExpected Record ( const FRenderFrameExtensionContext &InContext ) noexcept override;
    void Commit ( UInt64 InTimelineValue, FRenderFrameStatus &InOutStatus ) noexcept override;

private:

    [[nodiscard]] FRenderExtent3D ScaleExtent ( const FRenderExtent3D &InExtent ) const noexcept;

private:

    IRenderFeatureHost *Host = nullptr;
    Bool bSoftwareAdapter    = false;
    FShaderPipelineLibrary Library;
    FFrameResources Resources;
    FFrameGraph Graph;
    FCameraAccumulationState Accumulation;
};

} // namespace Lumen

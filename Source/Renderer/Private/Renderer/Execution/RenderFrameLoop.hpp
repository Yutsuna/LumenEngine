/**
 * @file RenderFrameLoop.hpp
 * @brief Per-frame orchestration; the only writer of FRenderFrameStatus.
 */

#pragma once

#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <Renderer/Backend/RenderFeatureHost.hpp>
#include <Renderer/Execution/RenderFeature.hpp>
#include <Renderer/Execution/RenderFrameInput.hpp>
#include <Renderer/Execution/RenderFrameResources.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Execution/RendererAssets.hpp>

namespace Lumen
{

class FRenderSnapshotStream;

namespace RHI
{
    class IRHIDevice;
}

/**
 * @class FRenderFrameLoop
 * @brief Unrolls one frame: wait, consume, acquire, record, submit, commit.
 * @details Components return TExpected; this class maps failures to frame results in one place.
 */
class FRenderFrameLoop final
{
public:

    FRenderFrameLoop ( FRenderFrameResources &InResources,
                       FRendererAssets &InAssets,
                       FRenderFeatureHost &InHost,
                       TSharedPtr<IRenderFeature> InFeature,
                       FRenderSnapshotStream &InStream,
                       RHI::IRHIDevice &InDevice ) noexcept;

    FRenderFrameLoop ( const FRenderFrameLoop & )           = delete;
    FRenderFrameLoop &operator=( const FRenderFrameLoop & ) = delete;

public:

    void Render ( const FRenderFrameRequest &InFrame, FRenderFrameStatus &InOutStatus ) noexcept;
    void Resize ( const FRenderExtent3D &InExtent, FRenderFrameStatus &InOutStatus ) noexcept;
    void Shutdown ( FRenderFrameStatus &InOutStatus ) noexcept;

private:

    [[nodiscard]] Bool CompletePrevious ( FRenderFrameStatus &InOutStatus ) noexcept;
    [[nodiscard]] Bool RecordFrame ( const FRenderFrameInput &InFrame, FRenderFrameStatus &InOutStatus ) noexcept;
    [[nodiscard]] Bool RecordDefault ( const FRenderFrameInput &InFrame, FRenderFrameStatus &InOutStatus ) noexcept;
    [[nodiscard]] Bool RecordFeature ( const FRenderFrameInput &InFrame, FRenderFrameStatus &InOutStatus ) noexcept;
    [[nodiscard]] Bool SubmitFrame ( FRenderFrameStatus &InOutStatus ) noexcept;

private:

    void PresentAcquired ( FRenderFrameStatus &InOutStatus ) noexcept;
    void MapReadback ( FRenderFrameStatus &InOutStatus ) noexcept;

private:

    FRenderFrameResources &Resources;
    FRendererAssets &Assets;
    FRenderFeatureHost &Host;
    TSharedPtr<IRenderFeature> Feature;
    FRenderSnapshotStream &Stream;
    RHI::IRHIDevice &Device;

    /** @brief Reused clear-only rendering description when no forward pass exists. */
    RHI::FRHIRenderingDesc ClearDesc{};
};

} // namespace Lumen

/**
 * @file RenderPathTracingPass.hpp
 * @brief Private path tracing pass: BVH/SSBO scene upload, temporal accumulation and tonemapped resolve.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Vec.hpp>
#include <RHI/Bindings/IRHIBindingLayout.hpp>
#include <RHI/Bindings/IRHIBindingSet.hpp>
#include <RHI/Pipelines/IRHIPipeline.hpp>
#include <RHI/Pipelines/IRHIPipelineLayout.hpp>
#include <RHI/Resources/IRHIBuffer.hpp>
#include <RHI/Resources/IRHISampler.hpp>
#include <RHI/Resources/IRHITexture.hpp>
#include <RHI/Resources/IRHITextureView.hpp>
#include <RHI/Shaders/IRHIShader.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <RHI/Types/RHIResourceState.hpp>
#include <Renderer/Execution/RenderBarrierCache.hpp>
#include <Renderer/Execution/RenderFrameInput.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/PathTracing/PathTracingBvh.hpp>
#include <Renderer/PathTracing/TemporalAccumulation.hpp>
#include <Templates/Array.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

class FRendererAssets;

namespace RHI
{

    class IRHIDevice;
    class IRHICommandList;
    class IRHIQueue;

} // namespace RHI

/**
 * @class FRenderPathTracingPass
 * @brief Executes the full unidirectional path tracing + temporal accumulation + ACES/sRGB resolve pass.
 */
class FRenderPathTracingPass final
{
public:

    /**
     * @brief Loads the packaged GLSL stages, creates pipelines and allocates internal accumulation targets.
     */
    [[nodiscard]] static TExpected<FRenderPathTracingPass, FRendererError>
    Create ( RHI::IRHIDevice &InDevice,
             const FPathTracingDesc &InDesc,
             const RHI::FRHIExtent3D &InOutputExtent,
             const TOptional<Maths::FVec3f> &InInitialSkyOverride = {} ) noexcept;

    FRenderPathTracingPass ( const FRenderPathTracingPass & )           = delete;
    FRenderPathTracingPass &operator=( const FRenderPathTracingPass & ) = delete;
    FRenderPathTracingPass ( FRenderPathTracingPass && )                = default;
    FRenderPathTracingPass &operator=( FRenderPathTracingPass && )      = default;
    ~FRenderPathTracingPass ()                                          = default;

public:

    /** @brief Resizes the internal accumulation textures and resets accumulation. */
    [[nodiscard]] TExpected<void, FRendererError> Resize ( RHI::IRHIDevice &InDevice,
                                                           const RHI::FRHIExtent3D &InOutputExtent ) noexcept;

    /** @brief Flattens/rebuilds BVH on scene change, traces one sample (until TargetSamples) and resolves to target. */
    [[nodiscard]] TExpected<UInt32, FRendererError> Record ( RHI::IRHICommandList &InCommandList,
                                                             RHI::IRHIDevice &InDevice,
                                                             RHI::IRHIQueue &InQueue,
                                                             const FRenderFrameInput &InFrame,
                                                             const FRendererAssets &InAssets,
                                                             const FRenderEnvironment &InEnvironment ) noexcept;

    /** @brief Advances sample counters and ping-pong slots after GPU submit succeeds. */
    void Commit ( FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Arms or clears the white-box uniform sky override and resets temporal accumulation. */
    void SetUniformSkyOverrideForTest ( const TOptional<Maths::FVec3f> &InRadiance ) noexcept;

    [[nodiscard]] UInt32 GetSampleCount () const noexcept;

private:

    struct FAccumulationTarget final
    {
        TOptional<TSharedRef<RHI::IRHITexture>> Texture;
        TOptional<TSharedRef<RHI::IRHITextureView>> View;
        TOptional<TSharedRef<RHI::IRHIBindingSet>> SampleBindingSet;
        RHI::ERHIResourceState State = RHI::ERHIResourceState::Common;
    };

    struct FSceneBuffers final
    {
        TArray<TOptional<TSharedRef<RHI::IRHIBuffer>>, 6U> Buffers{};
        TOptional<TSharedRef<RHI::IRHIBindingSet>> BindingSet;
        PathTracing::FPTSceneCounts Counts{};
        Bool bNeedsBarrier = false;
    };

    FRenderPathTracingPass () noexcept = default;

    [[nodiscard]] static RHI::FRHIExtent3D ComputeInternalExtent ( const RHI::FRHIExtent3D &InOutputExtent,
                                                                   Float32 InRenderScale ) noexcept;

    [[nodiscard]] static TExpected<void, FRendererError>
    CreateAccumulationTargets ( RHI::IRHIDevice &InDevice,
                                const RHI::FRHIExtent3D &InInternalExtent,
                                const TSharedRef<RHI::IRHIBindingLayout> &InTextureLayout,
                                const TSharedRef<RHI::IRHISampler> &InSampler,
                                TArray<FAccumulationTarget, 2U> &OutTargets ) noexcept;

    [[nodiscard]] TExpected<void, FRendererError> RebuildScene ( RHI::IRHIDevice &InDevice,
                                                                 RHI::IRHIQueue &InQueue,
                                                                 const FRenderFrameInput &InFrame,
                                                                 const FRendererAssets &InAssets ) noexcept;

    [[nodiscard]] TExpected<void, FRendererError>
    UploadSceneBuffers ( RHI::IRHIDevice &InDevice, RHI::IRHIQueue &InQueue, const PathTracing::FPTScene &InScene ) noexcept;

    [[nodiscard]] static TExpected<void, FRendererError> TransitionTexture ( RHI::IRHICommandList &InCommandList,
                                                                             FAccumulationTarget &InOutTarget,
                                                                             RHI::ERHIResourceState InAfter ) noexcept;

private:

    FPathTracingDesc Desc{};
    RHI::FRHIExtent3D InternalExtent{ 1U, 1U, 1U };
    TOptional<Maths::FVec3f> UniformSkyOverride;

    TOptional<TSharedRef<RHI::IRHIShader>> FullscreenVertexShader;
    TOptional<TSharedRef<RHI::IRHIShader>> AccumulatePixelShader;
    TOptional<TSharedRef<RHI::IRHIShader>> ResolvePixelShader;

    TOptional<TSharedRef<RHI::IRHIBindingLayout>> SceneBindingLayout;
    TOptional<TSharedRef<RHI::IRHIBindingLayout>> TextureBindingLayout;
    TOptional<TSharedRef<RHI::IRHISampler>> NearestSampler;

    TOptional<TSharedRef<RHI::IRHIPipelineLayout>> AccumulatePipelineLayout;
    TOptional<TSharedRef<RHI::IRHIPipelineLayout>> ResolvePipelineLayout;
    TOptional<TSharedRef<RHI::IRHIPipeline>> AccumulatePipeline;
    TOptional<TSharedRef<RHI::IRHIPipeline>> ResolvePipeline;

    TArray<FAccumulationTarget, 2U> AccumulationTargets{};
    FSceneBuffers SceneBuffers{};

    PathTracing::FTemporalAccumulationState Accumulation;
    Bool bTracedPendingSample = false;

    TOptional<FRenderMaterialId> LastFallbackMaterial;
    TOptional<FRenderGeometryId> LastMissingGeometry;

    FRenderBarrierCache BarrierCache;
    RHI::FRHIRenderingDesc RenderingDesc{};
};

} // namespace Lumen

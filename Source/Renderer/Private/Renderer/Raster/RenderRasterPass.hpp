/**
 * @file RenderRasterPass.hpp
 * @brief Private raster pass of the Surface materials: lit surfaces and sky in linear radiance, then their display.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Vec.hpp>
#include <Memory/Span.hpp>
#include <RHI/Bindings/IRHIBindingSet.hpp>
#include <RHI/Commands/RHIRenderingDesc.hpp>
#include <RHI/Resources/IRHISampler.hpp>
#include <RHI/Types/RHIExtent.hpp>
#include <Renderer/Execution/RenderBarrierCache.hpp>
#include <Renderer/Execution/RenderFrameInput.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Execution/RenderPassTargets.hpp>
#include <Renderer/Execution/RenderSettings.hpp>
#include <Renderer/Frame/RenderAssetTypes.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Renderer/Raster/RasterFrameParams.hpp>
#include <Renderer/Raster/RasterPipelines.hpp>
#include <Renderer/Raster/ShadowCascades.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

class FRendererAssets;
struct FRenderGeometryAsset;
struct FRenderMaterialAsset;

namespace RHI
{

    class IRHIDevice;
    class IRHICommandList;

} // namespace RHI

/**
 * @class FRenderRasterPass
 * @brief Draws every visible proxy whose material brings no shaders.
 * @details The depth the sun sees is drawn first, one map per cascade, from every visible proxy. Surfaces then the sky are
 *          drawn in linear radiance, at the render scale, and displayed into the frame target
 *          with the exposure and tone mapping of the path tracer. The display also leaves the scene depth, of the target
 *          extent, for what is drawn over the image. The cloud noise is baked once, and the average sky around every
 *          normal once per environment. All constants go through the command stream, so a frame may be recorded while
 *          the GPU still runs the one before.
 */
class FRenderRasterPass final
{
public:

    /** @brief Creates the pipelines from compiled programs, and the targets for an output extent. */
    [[nodiscard]] static TExpected<FRenderRasterPass, FRendererError>
    Create ( RHI::IRHIDevice &InDevice,
             const FRenderRasterShaderSet &InShaders,
             const FRenderSettings &InSettings,
             const RHI::FRHIExtent3D &InOutputExtent,
             const TOptional<Maths::FVec3f> &InInitialSkyOverride = {} ) noexcept;

    FRenderRasterPass ( const FRenderRasterPass & )           = delete;
    FRenderRasterPass &operator=( const FRenderRasterPass & ) = delete;
    FRenderRasterPass ( FRenderRasterPass && )                = default;
    FRenderRasterPass &operator=( FRenderRasterPass && )      = default;
    ~FRenderRasterPass ()                                     = default;

public:

    /** @brief Recreates the targets for a new output extent; no frame may still be using them. */
    [[nodiscard]] TExpected<void, FRendererError> Resize ( RHI::IRHIDevice &InDevice,
                                                           const RHI::FRHIExtent3D &InOutputExtent ) noexcept;

    /** @brief Whether InSettings replace the shadow maps: no frame may then still be using them. */
    [[nodiscard]] Bool ReplacesShadowMaps ( const FRenderSettings &InSettings ) const noexcept;

    /**
     * @brief Replaces the settings of the next frame; a new render scale or new shadow maps recreate targets, as Resize
     *        does. A refusal of the device keeps the previous settings and targets.
     */
    [[nodiscard]] TExpected<void, FRendererError> ApplySettings ( RHI::IRHIDevice &InDevice,
                                                                  const FRenderSettings &InSettings,
                                                                  const RHI::FRHIExtent3D &InOutputExtent ) noexcept;

    /** @brief Records one frame into the frame target and returns the draws it issues. */
    [[nodiscard]] TExpected<UInt32, FRendererError> Record ( RHI::IRHICommandList &InCommandList,
                                                             RHI::IRHIDevice &InDevice,
                                                             const FRenderFrameInput &InFrame,
                                                             const FRendererAssets &InAssets,
                                                             const FRenderEnvironment &InEnvironment ) noexcept;

    /** @brief Keeps what the recorded frame baked: call it once the frame is submitted. */
    void Commit () noexcept;
    void SetUniformSkyOverrideForTest ( const TOptional<Maths::FVec3f> &InRadiance ) noexcept;

    /** @brief Scene depth of the recorded frame, of the output extent and left in the depth write state. */
    [[nodiscard]] TSharedPtr<RHI::IRHITextureView> GetSceneDepth () const noexcept;

private:

    /**
     * @struct FSizedTargets
     * @brief Targets that follow the output extent and the render scale, with the set that displays them.
     */
    struct FSizedTargets final
    {
        RHI::FRHIExtent3D OutputExtent{};
        RHI::FRHIExtent3D InternalExtent{};
        FRenderPassTarget Color;       /**< Linear radiance, at the internal extent. */
        FRenderPassTarget Depth;       /**< Depth of the surfaces, at the internal extent. */
        FRenderPassTarget OutputDepth; /**< Depth upscaled with the image, at the output extent. */
        TSharedRef<RHI::IRHIBindingSet> DisplaySet;
    };

    /**
     * @struct FEnvironmentResources
     * @brief Targets and sets that do not follow the output extent.
     */
    struct FEnvironmentResources final
    {
        FRenderPassTarget CloudNoise;
        FRenderPassTarget SkyIrradiance;
        TSharedRef<RHI::IRHIBindingSet> IrradianceSet;
        TSharedRef<RHI::IRHIBindingSet> SkySet;
        TSharedRef<RHI::IRHISampler> NearestSampler;
        TSharedRef<RHI::IRHISampler> RepeatSampler;
        TSharedRef<RHI::IRHISampler> SmoothSampler;
        TSharedRef<RHI::IRHISampler> ShadowSampler;
    };

    /**
     * @struct FShadowResources
     * @brief The shadow maps, which follow the shadow settings, with the set the surfaces read them through. Without
     *        shadows, one texel stands for them.
     */
    struct FShadowResources final
    {
        FRenderPassTarget Maps; /**< One layer per cascade, read as an array. */
        TVector<TSharedRef<RHI::IRHITextureView>> Layers;
        TSharedRef<RHI::IRHIBindingSet> SurfaceSet;
    };

    /**
     * @struct FRasterDraw
     * @brief One visible mesh of the frame, drawn by the shadow maps and, unless it brings shaders, by the surfaces.
     */
    struct FRasterDraw final
    {
        const FRenderGeometryAsset *Geometry = nullptr;
        const FRenderMaterialAsset *Material = nullptr; /**< Null when the proxy names no registered material. */
        Maths::FMat4x4f World                = Maths::FMat4x4f::Identity();
    };

    [[nodiscard]] static TExpected<FEnvironmentResources, FRendererError>
    CreateEnvironmentResources ( RHI::IRHIDevice &InDevice, const Raster::FRasterPipelines &InPipelines ) noexcept;

    [[nodiscard]] static TExpected<FShadowResources, FRendererError>
    CreateShadowResources ( RHI::IRHIDevice &InDevice,
                            const Raster::FRasterPipelines &InPipelines,
                            const FEnvironmentResources &InEnvironmentResources,
                            const FShadowSettings &InSettings ) noexcept;

    [[nodiscard]] static TExpected<FSizedTargets, FRendererError>
    CreateSizedTargets ( RHI::IRHIDevice &InDevice,
                         const Raster::FRasterPipelines &InPipelines,
                         const TSharedRef<RHI::IRHISampler> &InSampler,
                         const RHI::FRHIExtent3D &InOutputExtent,
                         Float32 InRenderScale ) noexcept;

    FRenderRasterPass ( const FRenderSettings &InSettings,
                        const TOptional<Maths::FVec3f> &InInitialSkyOverride,
                        Raster::FRasterPipelines InPipelines,
                        FEnvironmentResources InEnvironmentResources,
                        FShadowResources InShadows,
                        FSizedTargets InTargets ) noexcept;

    /** @brief Frame members of the block but Shadow; World, Surface and the extent of the drawn image are set by each program. */
    [[nodiscard]] Raster::FRasterFrameParams BuildFrameParams ( const FRenderFrameInput &InFrame,
                                                                const FRenderEnvironment &InEnvironment ) const noexcept;

    /** @brief Draws one triangle covering InTarget with the pipeline of a program. */
    [[nodiscard]] TExpected<void, FRendererError>
    RecordFullscreen ( RHI::IRHICommandList &InCommandList,
                       FRenderPassTarget &InOutTarget,
                       ERenderRasterProgram InProgram,
                       const TOptional<TSharedRef<RHI::IRHIBindingSet>> &InBindingSet,
                       const RHI::FRHIExtent3D &InExtent,
                       Raster::FRasterFrameParams InParams ) noexcept;

    /** @brief Bakes what the environment of this frame still lacks. */
    [[nodiscard]] TExpected<UInt32, FRendererError> RecordBakes ( RHI::IRHICommandList &InCommandList,
                                                                  const FRenderEnvironment &InEnvironment,
                                                                  const Raster::FRasterFrameParams &InParams ) noexcept;

    /** @brief Lists what this frame draws, in proxy order. */
    [[nodiscard]] TExpected<void, FRendererError> GatherDraws ( const FRenderFrameInput &InFrame,
                                                                const FRendererAssets &InAssets ) noexcept;

    /** @brief Draws the maps of the cascades, then leaves them for the surfaces to read. */
    [[nodiscard]] TExpected<UInt32, FRendererError> RecordShadows ( RHI::IRHICommandList &InCommandList,
                                                                    const Raster::FShadowCascades &InCascades,
                                                                    const Raster::FRasterFrameParams &InParams ) noexcept;

    /** @brief Draws the surfaces then the sky into the linear radiance targets. */
    [[nodiscard]] TExpected<UInt32, FRendererError> RecordScene ( RHI::IRHICommandList &InCommandList,
                                                                  const Raster::FRasterFrameParams &InParams ) noexcept;

    [[nodiscard]] TExpected<UInt32, FRendererError> RecordSurfaces ( RHI::IRHICommandList &InCommandList,
                                                                     const Raster::FRasterFrameParams &InParams ) noexcept;

    /** @brief Draws the image, tone mapped, and its depth into the frame target and the output depth. */
    [[nodiscard]] TExpected<void, FRendererError> RecordDisplay ( RHI::IRHICommandList &InCommandList,
                                                                  const FRenderFrameInput &InFrame,
                                                                  const Raster::FRasterFrameParams &InParams ) noexcept;

private:

    FRenderSettings Settings{};
    TOptional<Maths::FVec3f> UniformSkyOverride;

    Raster::FRasterPipelines Pipelines;
    FEnvironmentResources EnvironmentResources;
    FShadowResources Shadows;
    FSizedTargets Targets;

    /** Draws of the frame being recorded, kept to reuse their storage. */
    TVector<FRasterDraw> Draws;

    Bool bCloudNoiseBaked = false;
    /** Environment generation the sky average was baked from, and the one of the frame not committed yet. */
    TOptional<UInt64> BakedGeneration;
    TOptional<UInt64> PendingGeneration;

    /** Last missing geometry already logged. */
    TOptional<FRenderGeometryId> LastMissingGeometry;

    FRenderPassTransitions Transitions;
    FRenderBarrierCache BarrierCache;
    RHI::FRHIRenderingDesc RenderingDesc{};
};

} // namespace Lumen

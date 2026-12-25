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
#include <Renderer/Execution/RendererAssets.hpp>
#include <Renderer/Frame/RenderAssetTypes.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>
#include <Renderer/Raster/EmitterLights.hpp>
#include <Renderer/Raster/RasterFrameParams.hpp>
#include <Renderer/Raster/RasterPipelines.hpp>
#include <Renderer/Raster/ShadowCascades.hpp>
#include <Renderer/Raster/TemporalState.hpp>
#include <Templates/Array.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace RHI
{

    class IRHIDevice;
    class IRHICommandList;

} // namespace RHI

/**
 * @class FRenderRasterPass
 * @brief Draws every visible proxy whose material brings no shaders.
 * @details The depth the sun sees is drawn first, one map per cascade, from every visible proxy. Surfaces then the sky are
 *          drawn in linear radiance, at the render scale, then the glass surfaces from the farthest to the nearest, the
 *          emissive surfaces lighting the others as sphere lights without shadows; that image is displayed into the target
 *          with the exposure and tone mapping of the path tracer. The display also leaves the scene depth, of the target
 *          extent, for what is drawn over the image. With MSAA the scene is drawn into multisampled targets and resolved
 *          before its display; with TAA its camera is shifted every frame and it is blended with a history; FXAA is not
 *          the business of this pass (FRenderFxaaPass). The cloud noise is baked once, and the average sky around every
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

    /**
     * @brief Whether InSettings replace targets (render scale, shadow maps, anti-aliasing): no frame may then still be
     *        using them.
     */
    [[nodiscard]] Bool ReplacesTargets ( const FRenderSettings &InSettings,
                                         const RHI::FRHIExtent3D &InOutputExtent ) const noexcept;

    struct FSettingsChange;

    /**
     * @brief Creates what InSettings need and changes nothing: a refusal of the device leaves the pass as it is.
     */
    [[nodiscard]] TExpected<FSettingsChange, FRendererError> PrepareSettings (
        RHI::IRHIDevice &InDevice, const FRenderSettings &InSettings, const RHI::FRHIExtent3D &InOutputExtent ) const noexcept;

    /** @brief Installs a prepared change for the next frame; no frame may still use the targets it replaces. */
    void CommitSettings ( FSettingsChange InChange ) noexcept;

    /** @brief Records one frame into the frame target and returns the draws it issues. */
    [[nodiscard]] TExpected<UInt32, FRendererError> Record ( RHI::IRHICommandList &InCommandList,
                                                             RHI::IRHIDevice &InDevice,
                                                             const FRenderFrameInput &InFrame,
                                                             const FRendererAssets &InAssets,
                                                             const FRenderEnvironment &InEnvironment ) noexcept;

    /** @brief Keeps what the recorded frame baked: call it once the frame is submitted. */
    void Commit () noexcept;
    /** @brief Forgets the images temporal anti-aliasing would reuse: the next one is not a continuation of them. */
    void ResetHistory () noexcept;
    void SetUniformSkyOverrideForTest ( const TOptional<Maths::FVec3f> &InRadiance ) noexcept;

    /** @brief Scene depth of the recorded frame, of the output extent and left in the depth write state. */
    [[nodiscard]] TSharedPtr<RHI::IRHITextureView> GetSceneDepth () const noexcept;

private:

    /**
     * @struct FMultisampledTargets
     * @brief Where MSAA draws the scene, with the set its resolve reads them through.
     */
    struct FMultisampledTargets final
    {
        FRenderPassTarget Color;
        FRenderPassTarget Depth;
        TSharedRef<RHI::IRHIBindingSet> ResolveSet;
    };

    /**
     * @struct FHistoryTargets
     * @brief Targets of TAA: the velocity and two images, written in turn, each with the sets that write and show it.
     */
    struct FHistoryTargets final
    {
        FRenderPassTarget Velocity;
        TArray<FRenderPassTarget, Raster::HistoryImageCount> Images;
        TVector<TSharedRef<RHI::IRHIBindingSet>> BlendSets;   /**< Indexed by the image written. */
        TVector<TSharedRef<RHI::IRHIBindingSet>> DisplaySets; /**< Indexed by the image shown. */
    };

    /**
     * @struct FSizedTargets
     * @brief Targets that follow the output extent, the render scale and the anti-aliasing, with their sets.
     */
    struct FSizedTargets final
    {
        RHI::FRHIExtent3D OutputExtent{};
        RHI::FRHIExtent3D InternalExtent{};
        FRenderPassTarget Color;       /**< Linear radiance, at the internal extent. */
        FRenderPassTarget Depth;       /**< Depth of the surfaces, at the internal extent. */
        FRenderPassTarget OutputDepth; /**< Depth upscaled with the image, at the output extent. */
        TSharedRef<RHI::IRHIBindingSet> DisplaySet;
        TOptional<FMultisampledTargets> Multisampled;
        TOptional<FHistoryTargets> History;
    };

    /**
     * @struct FEnvironmentResources
     * @brief Targets and sets that do not follow the output extent.
     */
    struct FEnvironmentResources final
    {
        FRenderPassTarget CloudNoise;
        FRenderPassTarget SkyIrradiance;
        FRenderPassTarget EmitterLights;
        TSharedRef<RHI::IRHIBindingSet> IrradianceSet;
        TSharedRef<RHI::IRHIBindingSet> SkySet;
        TSharedRef<RHI::IRHIBindingSet> RefractionSet;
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
     * @brief One visible mesh of the frame, drawn by the shadow maps and, unless it brings shaders, by the surfaces,
     *        opaque or glass.
     */
    struct FRasterDraw final
    {
        const FRenderGeometryAsset *Geometry     = nullptr;
        const FRenderMaterialAssetDesc *Material = nullptr; /**< Null when the proxy names no registered material. */
        Maths::FMat4x4f World                    = Maths::FMat4x4f::Identity();
        Maths::FMat4x4f PreviousWorld            = Maths::FMat4x4f::Identity(); /**< Followed with TAA only. */
        FRenderProxyId ProxyId;

        /** @brief World centre of the box of its mesh. */
        [[nodiscard]] Maths::FVec3f GetCenter () const noexcept;
        /** @brief Surface it is shaded with: the one of its material, else the default one, as the path tracer does. */
        [[nodiscard]] FSurfaceDesc GetSurface () const noexcept;
        /** @brief Whether it is a glass surface, drawn over what lies behind it. */
        [[nodiscard]] Bool IsGlass () const noexcept;
        /** @brief Whether its material brings shaders: the forward pass then draws it over the image. */
        [[nodiscard]] Bool IsShaded () const noexcept;
        /** @brief Whether it is neither: a surface that writes the depth of the scene. */
        [[nodiscard]] Bool IsOpaqueSurface () const noexcept;
        /** @brief Culling of its material, the back faces without one. */
        [[nodiscard]] ERenderCullMode GetCull () const noexcept;
    };

public:

    /**
     * @struct FSettingsChange
     * @brief Settings and the resources they need, prepared but not installed; empty where nothing changes.
     */
    struct FSettingsChange final
    {
        FRenderSettings Settings;
        TOptional<FShadowResources> Shadows;
        TOptional<Raster::FScenePipelines> ScenePipelines;
        TOptional<FSizedTargets> Targets;
    };

private:

    [[nodiscard]] static TExpected<FEnvironmentResources, FRendererError>
    CreateEnvironmentResources ( RHI::IRHIDevice &InDevice, const Raster::FRasterPipelines &InPipelines ) noexcept;

    [[nodiscard]] static TExpected<FShadowResources, FRendererError>
    CreateShadowResources ( RHI::IRHIDevice &InDevice,
                            const Raster::FRasterPipelines &InPipelines,
                            const FEnvironmentResources &InEnvironmentResources,
                            const FShadowSettings &InSettings ) noexcept;

    [[nodiscard]] Bool ReplacesShadowMaps ( const FShadowSettings &InSettings ) const noexcept;
    [[nodiscard]] Bool ReplacesSizedTargets ( const Raster::FSceneLayout &InLayout,
                                              Float32 InRenderScale,
                                              const RHI::FRHIExtent3D &InOutputExtent ) const noexcept;

    /** @brief What the scene is drawn into under these anti-aliasing settings. */
    [[nodiscard]] static Raster::FSceneLayout MakeSceneLayout ( const FAntiAliasingSettings &InSettings ) noexcept;

    [[nodiscard]] static TExpected<FSizedTargets, FRendererError>
    CreateSizedTargets ( RHI::IRHIDevice &InDevice,
                         const Raster::FRasterPipelines &InPipelines,
                         const FEnvironmentResources &InEnvironmentResources,
                         const RHI::FRHIExtent3D &InOutputExtent,
                         Float32 InRenderScale,
                         const Raster::FSceneLayout &InLayout ) noexcept;

    [[nodiscard]] static TExpected<FHistoryTargets, FRendererError>
    CreateHistoryTargets ( RHI::IRHIDevice &InDevice,
                           const Raster::FRasterPipelines &InPipelines,
                           const FEnvironmentResources &InEnvironmentResources,
                           const FRenderPassTarget &InColor,
                           const FRenderPassTarget &InDepth ) noexcept;

    FRenderRasterPass ( const FRenderSettings &InSettings,
                        const TOptional<Maths::FVec3f> &InInitialSkyOverride,
                        Raster::FRasterPipelines InPipelines,
                        FEnvironmentResources InEnvironmentResources,
                        FShadowResources InShadows,
                        Raster::FScenePipelines InScenePipelines,
                        FSizedTargets InTargets ) noexcept;

    /**
     * @brief Frame members of the block but Shadow, the camera not shifted yet; the draw members and the extent of the
     *        drawn image are set by each program.
     */
    [[nodiscard]] Raster::FRasterFrameParams BuildFrameParams ( const FRenderCameraRecord &InCamera,
                                                                const RHI::FRHIExtent3D &InOutputExtent,
                                                                const FRenderEnvironment &InEnvironment ) const noexcept;

    /**
     * @brief Shifts the camera of the block for TAA and follows where the camera and the draws were.
     * @return The history image this frame writes.
     */
    [[nodiscard]] UInt32 ApplyTemporal ( Raster::FRasterFrameParams &InOutParams ) noexcept;

    /** @brief Members of the block that change with each draw of a surface. */
    [[nodiscard]] static Raster::FRasterFrameParams MakeDrawParams ( const Raster::FRasterFrameParams &InParams,
                                                                     const FRasterDraw &InDraw ) noexcept;

    /**
     * @brief Draws one surface, binding its pipeline, textures and frame block first when it is not the one bound.
     * @param InTextures Null when the program samples nothing, here and below.
     */
    [[nodiscard]] static TExpected<void, FRendererError> RecordSurfaceDraw ( RHI::IRHICommandList &InCommandList,
                                                                             const TSharedRef<RHI::IRHIPipeline> &InPipeline,
                                                                             const TSharedRef<RHI::IRHIBindingSet> *InTextures,
                                                                             const Raster::FRasterFrameParams &InParams,
                                                                             const FRasterDraw &InDraw,
                                                                             const RHI::IRHIPipeline *&InOutBound ) noexcept;

    /** @brief Draws the glass surfaces over the opaque ones and the sky, from the farthest to the nearest. */
    [[nodiscard]] TExpected<UInt32, FRendererError> RecordGlass ( RHI::IRHICommandList &InCommandList,
                                                                  const Raster::FRasterFrameParams &InParams ) noexcept;

    /** @brief Draws one triangle covering InTarget, and its depth target when given, with the pipeline of a program. */
    [[nodiscard]] TExpected<void, FRendererError> RecordFullscreen ( RHI::IRHICommandList &InCommandList,
                                                                     FRenderPassTarget &InOutTarget,
                                                                     ERenderRasterProgram InProgram,
                                                                     const TSharedRef<RHI::IRHIBindingSet> *InTextures,
                                                                     const RHI::FRHIExtent3D &InExtent,
                                                                     Raster::FRasterFrameParams InParams,
                                                                     FRenderPassTarget *InOutDepth = nullptr ) noexcept;

    /** @brief Same, with the block of a program as given. */
    [[nodiscard]] TExpected<void, FRendererError> RecordFullscreenBlock ( RHI::IRHICommandList &InCommandList,
                                                                          FRenderPassTarget &InOutTarget,
                                                                          ERenderRasterProgram InProgram,
                                                                          const TSharedRef<RHI::IRHIBindingSet> *InTextures,
                                                                          const RHI::FRHIExtent3D &InExtent,
                                                                          TSpan<const Byte> InConstants,
                                                                          FRenderPassTarget *InOutDepth = nullptr ) noexcept;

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

    /** @brief Draws the surfaces then the sky into the linear radiance targets, multisampled with MSAA. */
    [[nodiscard]] TExpected<UInt32, FRendererError> RecordScene ( RHI::IRHICommandList &InCommandList,
                                                                  const Raster::FRasterFrameParams &InParams ) noexcept;

    [[nodiscard]] TExpected<UInt32, FRendererError> RecordSurfaces ( RHI::IRHICommandList &InCommandList,
                                                                     const Raster::FRasterFrameParams &InParams ) noexcept;

    /** @brief Resolves the samples (MSAA) or blends with the history (TAA), when either applies. */
    [[nodiscard]] TExpected<UInt32, FRendererError> RecordAntiAliasing ( RHI::IRHICommandList &InCommandList,
                                                                         const Raster::FRasterFrameParams &InParams,
                                                                         UInt32 InHistoryIndex ) noexcept;

    /** @brief Draws the image of InSet, tone mapped, and its depth into the frame target and the output depth. */
    [[nodiscard]] TExpected<void, FRendererError> RecordDisplay ( RHI::IRHICommandList &InCommandList,
                                                                  const FRenderFrameInput &InFrame,
                                                                  const Raster::FRasterFrameParams &InParams,
                                                                  const TSharedRef<RHI::IRHIBindingSet> &InSet ) noexcept;

    /** @brief Draws the depth of the surfaces again, at the output extent and unshifted. */
    [[nodiscard]] TExpected<UInt32, FRendererError> RecordOutputDepth ( RHI::IRHICommandList &InCommandList,
                                                                        const Raster::FRasterFrameParams &InParams ) noexcept;

private:

    FRenderSettings Settings{};
    TOptional<Maths::FVec3f> UniformSkyOverride;

    Raster::FRasterPipelines Pipelines;
    FEnvironmentResources EnvironmentResources;
    FShadowResources Shadows;
    Raster::FScenePipelines ScenePipelines;
    FSizedTargets Targets;
    Raster::FTemporalState Temporal;

    /** Draws of the frame being recorded, kept to reuse their storage. */
    TVector<FRasterDraw> Draws;
    /** Glass draws of that frame, as indices into Draws, the farthest first. */
    TVector<USize> GlassDraws;
    /** Emissive surfaces of that frame. */
    TVector<Raster::FEmitterSphere> Emitters;
    /** Lights the emitter texture holds, and those of the frame not committed yet. */
    TOptional<Raster::FEmitterLightParams> BakedLights;
    TOptional<Raster::FEmitterLightParams> PendingLights;

    Bool bCloudNoiseBaked = false;
    /** Environment generation the sky average was baked from, and the one of the frame not committed yet. */
    TOptional<UInt64> BakedGeneration;
    TOptional<UInt64> PendingGeneration;

    FDrawnGeometryLookup DrawnGeometry;

    FRenderPassTransitions Transitions;
    FRenderBarrierCache BarrierCache;
    RHI::FRHIRenderingDesc RenderingDesc{};
};

} // namespace Lumen

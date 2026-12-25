/**
 * @file RendererSession.hpp
 * @brief Composition root of one Start..Stop renderer lifetime.
 */

#pragma once

#include <HAL/PlatformMutex.hpp>
#include <Maths/Vec.hpp>
#include <Memory/SharedPtr.hpp>

#include <Renderer/Backend/RenderBackendSelection.hpp>
#include <Renderer/Backend/RenderFeatureHost.hpp>
#include <Renderer/Execution/RenderExecutor.hpp>
#include <Renderer/Execution/RenderFrameLoop.hpp>
#include <Renderer/Execution/RenderFrameResources.hpp>
#include <Renderer/Execution/Renderer.hpp>
#include <Renderer/Execution/RendererAssets.hpp>

#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

/**
 * @struct FRendererSession
 * @brief Owns the executor, the selected backend and the frame resources; contains no frame logic.
 * @details Render-thread commands are dispatched to FRenderFrameLoop; every other method is a
 *          one-line control-plane delegation.
 */
struct FRendererSession final : IRenderCommandHandler
{
    FRendererSession () noexcept = default;

public:

    [[nodiscard]] TExpected<void, FRendererError> Start ( const FRendererDesc &InDesc ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RequestRender ( UInt64 InFrameIndex ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RequestResize ( const FRenderExtent3D &InExtent ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RequestEnvironmentUpdate ( const FRenderEnvironment &InEnvironment ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RequestTechnique ( ERenderTechnique InTechnique ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RequestSettings ( const FRenderSettings &InSettings ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RequestAddPostFeature ( FRenderPostFeature InFeature ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RequestRemovePostFeature ( FStringView InName ) noexcept;

public:

    void RequestStop () noexcept;
    void Join () noexcept;
    void SwapStatusBuffers () noexcept;
    void HandleRenderCommand ( const FRenderCommand &InCommand, FRenderFrameStatus &InOutStatus ) noexcept override;
    [[nodiscard]] Bool HandleIdle ( FRenderFrameStatus &InOutStatus ) noexcept override;

public:

    [[nodiscard]] Bool IsRunning () const noexcept;
    [[nodiscard]] const FString &GetDeviceName () const noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RegisterGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RegisterMaterial ( const FRenderMaterialAssetDesc &InDesc ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RequestCreateGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RequestCreateMaterial ( const FRenderMaterialAssetDesc &InDesc ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RequestReleaseGeometry ( FRenderGeometryId InId ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RequestReleaseMaterial ( FRenderMaterialId InId ) noexcept;
    [[nodiscard]] TVector<FRenderAssetFailure> DrainAssetFailures () noexcept;
    [[nodiscard]] FRenderSettings GetSettings () noexcept;
    [[nodiscard]] TOptional<TSpan<const Byte>> GetReadbackData () const noexcept;
    [[nodiscard]] const FRenderFrameStatus &GetStatus () const noexcept;
    [[nodiscard]] const TOptional<FRendererError> &GetLastError () const noexcept;

private:

    friend struct FRendererInternalAccess;

    FRenderExecutor Executor;
    FSelectedRenderBackend Backend;
    TSharedPtr<FRenderFeatureHost> FeatureHost;
    FRenderSnapshotStream *SnapshotStream = nullptr;
    TOptional<FRenderFrameResources> Resources;
    FRendererAssets Assets;

    /**
     * @brief Environment state across the Start boundary: control-time before it, render-thread after it.
     * @details PendingEnvironment is written only before Start (the pending-asset contract);
     *          RenderEnvironment is written by the inbox drain on the render thread and read there
     *          by the path tracing pass. The two phases never overlap, so neither needs a lock.
     */
    TOptional<FRenderEnvironment> PendingEnvironment;
    FRenderEnvironment RenderEnvironment{};
    TOptional<Maths::FVec3f> PendingSkyOverrideForTest;
    Bool bStarted = false;

    /**
     * @brief Technique switching inputs fixed at Start (written before the render thread exists, read-only after).
     * @details PathTracingShaders is the session-owned copy the frame loop builds a path tracing pass from
     *          when a switch needs one.
     */
    ERenderTechniqueMask AllowedTechniques = ERenderTechniqueMask::None;
    /** Samples per pixel the device can rasterize, color and depth alike: the most MSAA may be asked for. */
    UInt32 MaxSampleCount  = 1U;
    Bool bHasCustomFeature = false;
    FRenderPathTracingShaderSet PathTracingShaders;

    TOptional<FRenderFrameLoop> Loop;
    TOptional<TSharedRef<RHI::IRHIDevice>> InjectedDevice;
    TSharedPtr<RHI::IRHISwapchain> InjectedSwapchain;

    /**
     * @brief Coalescing state for resize requests: only the latest extent is ever applied.
     * @details RequestResize overwrites PendingResizeExtent on every call; the render thread drains it
     *          (falling back to LastResizeExtent for superseded commands queued behind it) so a burst of
     *          intermediate extents costs one rebuild instead of one per queued command.
     */
    HAL::FPlatformMutex ResizeMutex;
    TOptional<FRenderExtent3D> PendingResizeExtent;
    TOptional<FRenderExtent3D> LastResizeExtent;

    /**
     * @enum EAssetInboxKind
     * @brief One dynamic asset operation kind crossing to the render thread.
     */
    enum class EAssetInboxKind : UInt8
    {
        CreateGeometry,
        CreateMaterial,
        ReleaseGeometry,
        ReleaseMaterial,
        EnvironmentUpdate,
        TechniqueChange,
        SettingsChange,
        AddPostFeature,
        RemovePostFeature,
        TestSkyOverride,
    };

    /**
     * @struct FAssetInboxItem
     * @brief Owning payload of one dynamic asset operation (copied on the control thread).
     */
    struct FAssetInboxItem final
    {
        EAssetInboxKind Kind = EAssetInboxKind::CreateGeometry;
        FRenderGeometryId GeometryId{};
        FRenderMaterialId MaterialId{};
        TVector<Maths::FVec3f> Positions;
        TVector<Maths::FVec3f> Colors;
        TVector<Maths::FVec3f> Normals;
        TVector<UInt32> Indices;
        TSharedPtr<const FRenderShaderSet> Shaders;
        TOptional<FSurfaceDesc> Surface{};
        ERenderCullMode Cull = ERenderCullMode::Back;
        FRenderEnvironment Environment{};
        ERenderTechnique Technique = ERenderTechnique::Raster;
        FRenderSettings Settings{};
        TOptional<Maths::FVec3f> SkyOverride{};
        FRenderPostFeature PostFeature{};
    };

    /** @return CapabilityUnsupported, naming the maximum, when MSAA asks for more samples than the device has. */
    [[nodiscard]] TExpected<void, FRendererError> CheckSampleCount ( const FRenderSettings &InSettings ) const noexcept;

    [[nodiscard]] TExpected<void, FRendererError> PublishAssetItem ( FAssetInboxItem InItem ) noexcept;
    void DrainAssetInbox ( FRenderFrameStatus &InOutStatus ) noexcept;

    /** @brief Accepted settings go back to those in effect, unless others were requested after InRefused. */
    void RestoreSettings ( const FRenderSettings &InRefused ) noexcept;
    void SetUniformSkyOverrideForTest ( const TOptional<Maths::FVec3f> &InRadiance ) noexcept;

    /**
     * @brief Ordered dynamic asset operations awaiting the render thread.
     * @details Item lifetime is independent of executor-marker acceptance: an enqueue rejected
     *          with QueueFull loses only the wake-up hint, never the item (see PublishAssetItem).
     */
    HAL::FPlatformMutex AssetMutex;
    TVector<FAssetInboxItem> AssetInbox;
    TVector<FRenderAssetFailure> AssetFailures;

    /** @brief Settings last accepted, guarded by AssetMutex; the loop holds the ones in effect. */
    FRenderSettings AcceptedSettings{};
};

/**
 * @struct FRendererInternalAccess
 * @brief Private test seam over the facade's session.
 */
struct FRendererInternalAccess final
{
    [[nodiscard]] static FRendererSession &Get ( FRenderer &InRenderer ) noexcept;
    static void SetInjectedDevice ( FRenderer &InRenderer,
                                    TSharedRef<RHI::IRHIDevice> InDevice,
                                    TSharedPtr<RHI::IRHISwapchain> InSwapchain ) noexcept;
    [[nodiscard]] static USize GetPipelineCacheSize ( FRenderer &InRenderer ) noexcept;
    static void SetUniformSkyOverrideForTest ( FRenderer &InRenderer, const TOptional<Maths::FVec3f> &InRadiance ) noexcept;
};

} // namespace Lumen

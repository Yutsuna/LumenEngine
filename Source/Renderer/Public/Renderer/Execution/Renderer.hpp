/**
 * @file Renderer.hpp
 * @brief Backend-neutral renderer facade driving one render executor.
 */

#pragma once

#include <RendererExport.hpp>

#include <Core/CoreTypes.hpp>
#include <Core/NonCopyable.hpp>
#include <Core/NonMovable.hpp>

#include <HAL/NativeWindowHandles.hpp>
#include <Renderer/Execution/RenderFeature.hpp>
#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Execution/RenderSettings.hpp>
#include <Renderer/Frame/RenderAssetTypes.hpp>
#include <Renderer/Frame/RenderFrameContracts.hpp>

#include <Memory/Span.hpp>
#include <Memory/UniquePtr.hpp>
#include <String/String.hpp>
#include <String/StringView.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

class FRenderSnapshotStream;
struct FRendererSession;
struct FRendererInternalAccess;

/**
 * @struct FRendererDesc
 * @brief Composition-root inputs; no backend factory, device or swapchain is accepted.
 */
struct RENDERER_EXPORT FRendererDesc final
{
    FRenderSnapshotStream *SnapshotStream = nullptr;
    FRenderExtent3D Extent{ .Width = 64U, .Height = 64U, .Depth = 1U };
    TOptional<FNativeWindowHandles> NativeWindow;
    ERendererBackend Backend = ERendererBackend::Auto;
    USize CommandCapacity    = 64ULL;
    FRenderShaderSet Shaders;
    ERenderTechnique Technique = ERenderTechnique::Raster;
    FRenderSettings Settings{};
    USize ProxyCapacity = 256ULL;
    USize AssetCapacity = 64ULL;
    FRenderFrameReadbackDesc Readback;
    TSharedPtr<IRenderFeature> Feature;
    FRenderPathTracingShaderSet PathTracingShaders{};
    /** Programs of the raster pass, which draws the Surface materials; empty leaves every draw to the forward pass. */
    FRenderRasterShaderSet RasterShaders{};

    /** Features recorded after the main content, initialized at Start; names must be unique and non-empty. */
    TVector<FRenderPostFeature> PostFeatures{};

    /**
     * Techniques RequestTechnique may switch to at runtime; Technique itself is always allowed, so the
     * default (None) keeps the session on its starting technique. Allowing PathTracing requires
     * PathTracingShaders and keeps CPU copies of every geometry for the BVH.
     */
    ERenderTechniqueMask AllowedTechniques = ERenderTechniqueMask::None;
};

/**
 * @class FRenderer
 * @brief Owns the render thread and turns render commands into portable submissions.
 */
class RENDERER_EXPORT FRenderer final : public FNonCopyable, public FNonMovable
{
public:

    FRenderer () noexcept;
    ~FRenderer () noexcept;

public:

    /** @brief Creates the private backend resources and starts one render thread. */
    [[nodiscard]] TExpected<void, FRendererError> Start ( const FRendererDesc &InDesc ) noexcept;

    /** @brief Enqueues a latest-snapshot render request. */
    [[nodiscard]] TExpected<void, FRendererError> RequestRender ( UInt64 InFrameIndex ) noexcept;

    /** @brief Enqueues a resize applied on the render thread. */
    [[nodiscard]] TExpected<void, FRendererError> RequestResize ( const FRenderExtent3D &InExtent ) noexcept;

    /**
     * @brief Pushes session-side environment state (generation included) to the renderer.
     * @details Before Start this is a control-time value like RegisterGeometry; afterwards it crosses
     *          the ordered asset inbox and is applied at its head before the next frame. Invalid
     *          values fail synchronously with InvalidDesc; after a stopped session, InvalidState.
     */
    [[nodiscard]] TExpected<void, FRendererError> RequestEnvironmentUpdate ( const FRenderEnvironment &InEnvironment ) noexcept;

    /**
     * @brief Switches the shading technique of a running session without recreating the device.
     * @details Validated synchronously (defined technique, allowed set, no custom render feature), then
     *          applied on the render thread before the next frame: the in-flight frame completes, the
     *          previous technique's pass is released and the new one is created with the current settings.
     *          A failure on the render thread keeps the previous technique and is drained as an
     *          `ERenderAssetKind::Technique` failure; `FRenderFrameStatus::Technique` reports the
     *          technique in effect. Requesting the technique already in effect changes nothing.
     * @return NotRunning, InvalidDesc (undefined technique), CapabilityUnsupported (not in
     *         AllowedTechniques) or InvalidState (custom render feature present).
     */
    [[nodiscard]] TExpected<void, FRendererError> RequestTechnique ( ERenderTechnique InTechnique ) noexcept;

    /**
     * @brief Replaces the settings of a running session, whichever technique they concern.
     * @details Validated synchronously, then applied on the render thread before the next frame. Exposure, history and
     *          denoiser settings show on the next image; what changes the light of a path restarts the accumulation; a
     *          new RenderScale recreates the targets once the in-flight frame completes. Settings of the technique not in
     *          effect are kept until it is. A failure on the render thread keeps the previous settings and is drained as
     *          an `ERenderAssetKind::Settings` failure.
     * @return NotRunning, InvalidDesc naming the setting and its range, or CapabilityUnsupported when MSAA asks for more
     *         samples than the GPU has (the message gives the maximum).
     */
    [[nodiscard]] TExpected<void, FRendererError> RequestSettings ( const FRenderSettings &InSettings ) noexcept;

    /** @brief Settings last given to Start or RequestSettings, or those kept when the render thread could not apply them. */
    [[nodiscard]] FRenderSettings GetSettings () const noexcept;

    /**
     * @brief Adds a post feature to a running session; it is initialized on the render thread before the next frame.
     * @details Validated synchronously (non-empty unique-by-render-thread name, valid feature). A name already
     *          present, or an Initialize failure, is drained as an `ERenderAssetKind::PostFeature` failure and the
     *          feature is not added. Works with any technique and with a custom main feature.
     * @return NotRunning or InvalidDesc.
     */
    [[nodiscard]] TExpected<void, FRendererError> RequestAddPostFeature ( FRenderPostFeature InFeature ) noexcept;

    /** @brief Removes a post feature by name once the in-flight frame completed; an unknown name is a no-op. */
    [[nodiscard]] TExpected<void, FRendererError> RequestRemovePostFeature ( FStringView InName ) noexcept;

    /** @brief Drains queued commands, then stops the render thread. Idempotent. */
    void RequestStop () noexcept;

    /** @brief Requests stop if needed and joins the render thread. */
    void Join () noexcept;

    /** @brief Requests stop, joins the render thread and releases every backend resource. */
    void Shutdown () noexcept;

    /** @brief Returns whether the render thread is currently running. */
    [[nodiscard]] Bool IsRunning () const noexcept;

    /** @brief Adapter name chosen at Start; empty until a backend was created. */
    [[nodiscard]] const FString &GetDeviceName () const noexcept;

    /**
     * @brief Registers indexed geometry for one opaque asset before Start.
     * @details Control-time operation on the caller thread; data is copied before the render thread exists.
     */
    [[nodiscard]] TExpected<void, FRendererError> RegisterGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept;

    /**
     * @brief Registers one material for this renderer before Start.
     * @details Control-time operation on the caller thread, mirroring RegisterGeometry:
     *          after Start, materials arrive through the ordered asset commands instead.
     */
    [[nodiscard]] TExpected<void, FRendererError> RegisterMaterial ( const FRenderMaterialAssetDesc &InDesc ) noexcept;

    /**
     * @brief Queues dynamic geometry creation after Start; the upload runs on the render thread.
     * @details Success means the descriptor was validated and copied into the ordered asset
     *          inbox, not that the upload completed: creation failures are drained through
     *          DrainAssetFailures. Requires a running renderer (see RegisterGeometry before Start).
     */
    [[nodiscard]] TExpected<void, FRendererError> RequestCreateGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept;

    /** @brief Queues dynamic material registration after Start; same contract as RequestCreateGeometry. */
    [[nodiscard]] TExpected<void, FRendererError> RequestCreateMaterial ( const FRenderMaterialAssetDesc &InDesc ) noexcept;

    /** @brief Queues ordered geometry removal after Start; recorded frames keep their retained buffers. */
    [[nodiscard]] TExpected<void, FRendererError> RequestReleaseGeometry ( FRenderGeometryId InId ) noexcept;

    /** @brief Queues ordered material removal after Start. */
    [[nodiscard]] TExpected<void, FRendererError> RequestReleaseMaterial ( FRenderMaterialId InId ) noexcept;

    /** @brief Returns (and clears) dynamic creation failures diagnosed on the render thread. */
    [[nodiscard]] TVector<FRenderAssetFailure> DrainAssetFailures () noexcept;

    /** @brief Returns the last completed readback span; valid until the next consumed frame. */
    [[nodiscard]] TOptional<TSpan<const Byte>> GetReadbackData () const noexcept;

    /** @brief Promotes the latest status. Only one reader thread may call this function. */
    void SwapStatusBuffers () noexcept;

    [[nodiscard]] const FRenderFrameStatus &GetStatus () const noexcept;

    /**
     * @brief Returns the diagnostic of the last failed frame phase, if any.
     * @details Promoted together with the status by `SwapStatusBuffers()`; empty when the
     *          last completed frame succeeded. Valid until the next promotion.
     */
    [[nodiscard]] const TOptional<FRendererError> &GetLastError () const noexcept;

private:

    friend struct FRendererInternalAccess;

    TUniquePtr<FRendererSession> Session;
};

} // namespace Lumen

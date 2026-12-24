/**
 * @file RendererAssets.hpp
 * @brief Declared geometry, mesh proxies, and snapshot synchronization for the renderer.
 */

#pragma once

#include <Renderer/Execution/RenderFrameTypes.hpp>
#include <Renderer/Frame/RenderAssetRegistry.hpp>
#include <Renderer/Frame/RenderAssetTypes.hpp>
#include <Renderer/Frame/RenderProxyRegistry.hpp>
#include <Renderer/Frame/RenderProxyTypes.hpp>

#include <Maths/Vec.hpp>
#include <Memory/Span.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace RHI
{

    class IRHIDevice;
    class IRHIQueue;

} // namespace RHI

struct FRenderSnapshotView;

/**
 * @struct FRenderMaterialAsset
 * @brief One registered material on the session side (render thread ownership).
 * @details CPU values only: the shared immutable shader set and authored culling.
 *          Device pipelines derived from it live in the forward pass cache, keyed by
 *          shader-set identity and culling, and are evicted by entry use counts.
 */
struct FRenderMaterialAsset final
{
    FRenderMaterialId Id;
    TSharedPtr<const FRenderShaderSet> Shaders;
    TOptional<FSurfaceDesc> Surface{};
    ERenderCullMode Cull = ERenderCullMode::Back;
};

/**
 * @class FRendererAssets
 * @brief Owns pending geometry, the proxy registry, and the geometry asset registry.
 * @details Registration is a control-time operation; synchronization copies one snapshot's
 *          meshes and transforms into the proxy registry for the frame recorder to consume.
 */
class FRendererAssets final
{
public:

    FRendererAssets () noexcept;

public:

    void Reset ( USize InProxyCapacity, USize InAssetCapacity, Bool bInRetainCpuGeometry = false ) noexcept;

public:

    /** @brief Registers a geometry asset for use in the renderer. */
    [[nodiscard]] TExpected<void, FRendererError> RegisterGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept;

    /** @brief Registers a material asset for use in the renderer. */
    [[nodiscard]] TExpected<void, FRendererError> RegisterMaterial ( const FRenderMaterialAssetDesc &InDesc ) noexcept;

    /** @brief Pre-Start counterpart of RegisterMaterial; pending entries activate at Start (mirrors pending geometry). */
    [[nodiscard]] TExpected<void, FRendererError> RegisterPendingMaterial ( const FRenderMaterialAssetDesc &InDesc ) noexcept;

    /** @brief Moves pre-Start pending materials into the live registry, enforcing the session capacity. */
    [[nodiscard]] TExpected<void, FRendererError> ActivatePendingMaterials () noexcept;

public:

    /** @brief Uploads pending geometry to the renderer and releases its pending CPU copies on success. */
    [[nodiscard]] TExpected<void, FRendererError> UploadPending ( RHI::IRHIDevice &InDevice, RHI::IRHIQueue &InQueue ) noexcept;

    /** @brief Uploads one geometry immediately; the dynamic (render-thread) counterpart of RegisterGeometry. */
    [[nodiscard]] TExpected<void, FRendererError>
    UploadGeometryNow ( RHI::IRHIDevice &InDevice, RHI::IRHIQueue &InQueue, const FRenderGeometryAssetDesc &InDesc ) noexcept;

public:

    /** @brief Releases a geometry asset from the renderer. */
    [[nodiscard]] Bool ReleaseGeometry ( FRenderGeometryId InId ) noexcept;

    /** @brief Releases a material asset from the renderer. */
    [[nodiscard]] TOptional<FRenderMaterialAsset> ReleaseMaterial ( FRenderMaterialId InId ) noexcept;

    /** @brief Syncs proxy entries with the renderer state. */
    [[nodiscard]] TExpected<void, FRendererError> SyncProxies ( const FRenderSnapshotView &InView,
                                                                UInt32 &OutRejectedCount ) noexcept;

    /** @brief Returns the proxy entries managed by this asset registry. */
    [[nodiscard]] TSpan<const FRenderProxyEntry> GetEntries () const noexcept;

    /** @brief Returns the number of proxy entries managed by this asset registry. */
    [[nodiscard]] USize GetSize () const noexcept;

    /** @brief Finds a geometry asset by its ID. */
    [[nodiscard]] const FRenderGeometryAsset *FindAsset ( FRenderGeometryId InId ) const noexcept;

    /** @brief Finds a material asset by its ID. */
    [[nodiscard]] const FRenderMaterialAsset *FindMaterial ( FRenderMaterialId InId ) const noexcept;

    /** @brief Returns the material assets managed by this asset registry. */
    [[nodiscard]] TSpan<const FRenderMaterialAsset> GetMaterials () const noexcept;

    /** @brief Monotonic asset-registry revision bumped on every mutation. */
    [[nodiscard]] UInt64 GetRevision () const noexcept;

private:

    struct FPendingGeometry final
    {
        FRenderGeometryId Id;
        TVector<Maths::FVec3f> Positions;
        TVector<Maths::FVec3f> Colors;
        TVector<Maths::FVec3f> Normals;
        TVector<UInt32> Indices;
    };

    TVector<FPendingGeometry> PendingGeometry;
    TVector<FRenderMaterialAsset> PendingMaterials;
    FRenderProxyRegistry Proxies;
    FRenderAssetRegistry Assets;
    TVector<FRenderMaterialAsset> Materials;
    USize AssetCapacity = 64ULL;
    UInt64 Revision     = 1ULL;
};

/**
 * @brief Transform a proxy is drawn with this frame, the same rule for every technique.
 * @return Empty when the proxy or its transform is hidden; GraphFailed when the snapshot holds no transform for a visible
 *         proxy, which means the frame and the proxy registry disagree.
 */
[[nodiscard]] TExpected<TOptional<FRenderTransformRecord>, FRendererError>
ResolveVisibleTransform ( const FRenderSnapshotView &InSnapshot, const FRenderProxyEntry &InProxy ) noexcept;

} // namespace Lumen

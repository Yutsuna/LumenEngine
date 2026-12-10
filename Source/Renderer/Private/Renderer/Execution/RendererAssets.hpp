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

    void Reset ( USize InProxyCapacity, USize InAssetCapacity ) noexcept;

    [[nodiscard]] TExpected<void, FRendererError> RegisterGeometry ( const FRenderGeometryAssetDesc &InDesc ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> UploadPending ( RHI::IRHIDevice &InDevice, RHI::IRHIQueue &InQueue ) noexcept;
    /** @brief Uploads one geometry immediately; the dynamic (render-thread) counterpart of RegisterGeometry. */
    [[nodiscard]] TExpected<void, FRendererError>
    UploadGeometryNow ( RHI::IRHIDevice &InDevice, RHI::IRHIQueue &InQueue, const FRenderGeometryAssetDesc &InDesc ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> RegisterMaterial ( const FRenderMaterialAssetDesc &InDesc ) noexcept;
    /** @brief Pre-Start counterpart of RegisterMaterial; pending entries activate at Start (mirrors pending geometry). */
    [[nodiscard]] TExpected<void, FRendererError> RegisterPendingMaterial ( const FRenderMaterialAssetDesc &InDesc ) noexcept;
    /** @brief Moves pre-Start pending materials into the live registry, enforcing the session capacity. */
    [[nodiscard]] TExpected<void, FRendererError> ActivatePendingMaterials () noexcept;
    [[nodiscard]] Bool ReleaseGeometry ( FRenderGeometryId InId ) noexcept;
    [[nodiscard]] TOptional<FRenderMaterialAsset> ReleaseMaterial ( FRenderMaterialId InId ) noexcept;
    [[nodiscard]] TExpected<void, FRendererError> SyncProxies ( const FRenderSnapshotView &InView,
                                                                UInt32 &OutRejectedCount ) noexcept;

    [[nodiscard]] TSpan<const FRenderProxyEntry> GetEntries () const noexcept;
    [[nodiscard]] USize GetSize () const noexcept;
    [[nodiscard]] const FRenderGeometryAsset *FindAsset ( FRenderGeometryId InId ) const noexcept;
    [[nodiscard]] const FRenderMaterialAsset *FindMaterial ( FRenderMaterialId InId ) const noexcept;
    [[nodiscard]] TSpan<const FRenderMaterialAsset> GetMaterials () const noexcept;

private:

    struct FPendingGeometry final
    {
        FRenderGeometryId Id;
        TVector<Maths::FVec3f> Positions;
        TVector<Maths::FVec3f> Colors;
        TVector<UInt32> Indices;
    };

    TVector<FPendingGeometry> PendingGeometry;
    TVector<FRenderMaterialAsset> PendingMaterials;
    FRenderProxyRegistry Proxies;
    FRenderAssetRegistry Assets;
    TVector<FRenderMaterialAsset> Materials;
    USize AssetCapacity = 64ULL;
};

} // namespace Lumen

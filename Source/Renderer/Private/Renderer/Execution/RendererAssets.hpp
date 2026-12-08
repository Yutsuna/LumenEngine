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
    [[nodiscard]] TExpected<void, FRendererError> SyncProxies ( const FRenderSnapshotView &InView ) noexcept;

    [[nodiscard]] TSpan<const FRenderProxyEntry> GetEntries () const noexcept;
    [[nodiscard]] USize GetSize () const noexcept;
    [[nodiscard]] const FRenderGeometryAsset *FindAsset ( FRenderAssetId InId ) const noexcept;

private:

    struct FPendingGeometry final
    {
        FRenderAssetId Id;
        TVector<Maths::FVec3f> Positions;
        TVector<Maths::FVec3f> Colors;
        TVector<UInt32> Indices;
    };

    TVector<FPendingGeometry> PendingGeometry;
    FRenderProxyRegistry Proxies;
    FRenderAssetRegistry Assets;
    USize AssetCapacity = 64ULL;
};

} // namespace Lumen

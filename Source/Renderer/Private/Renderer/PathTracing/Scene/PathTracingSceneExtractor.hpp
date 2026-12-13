/**
 * @file PathTracingSceneExtractor.hpp
 * @brief Extracts the packed path tracing scene from a frame snapshot and the asset registry.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Pair.hpp>
#include <Templates/Vector.hpp>

#include <Renderer/Execution/RenderFrameInput.hpp>
#include <Renderer/Execution/RendererAssets.hpp>
#include <Renderer/Frame/RenderAssetTypes.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvh.hpp>
#include <Rendering/RenderRecords.hpp>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @class FPTSceneExtractor
     * @brief Builds the packed BVH scene of the visible proxies of one frame.
     * @details Borrows the frame snapshot, the asset registry and the two warn-once lists owned by the GPU
     *          resources (no copies of the snapshot or assets). Visible proxies become mesh instances over
     *          borrowed geometry spans; a missing transform fails the extraction, while missing geometry is
     *          skipped and a missing material surface falls back to the default surface, both warned once.
     */
    class FPTSceneExtractor final
    {
    public:

        FPTSceneExtractor ( const FRenderFrameInput &InFrame,
                            const FRendererAssets &InAssets,
                            UInt64 InMaxBufferBytes,
                            TVector<FRenderGeometryId> &OutWarnedMissingGeometries,
                            TVector<FRenderMaterialId> &OutWarnedFallbackMaterials ) noexcept;

        FPTSceneExtractor ( const FPTSceneExtractor & )           = delete;
        FPTSceneExtractor &operator=( const FPTSceneExtractor & ) = delete;

        /**
         * @brief Extracts every visible proxy into a built scene, bounded by the device buffer limit.
         * @return Failure when a visible proxy has no transform in the current snapshot, or a build failure.
         */
        [[nodiscard]] TExpected<FPTScene, FRendererError> Extract () noexcept;

    private:

        /** @brief Appends the instance of one visible proxy, or skips it when nothing traceable remains. */
        [[nodiscard]] TExpected<void, FRendererError> AppendProxyInstance ( const FRenderProxyEntry &InProxy ) noexcept;

        /** @brief Surface index of the proxy material, or the default surface when it carries no description. */
        UInt32 ResolveSurfaceIndex ( const FRenderProxyEntry &InProxy ) noexcept;

        const FRenderFrameInput &Frame;
        const FRendererAssets &Assets;
        UInt64 MaxBufferBytes;
        TVector<FRenderGeometryId> &WarnedMissingGeometries;
        TVector<FRenderMaterialId> &WarnedFallbackMaterials;
        TVector<FSurfaceDesc> Surfaces;
        TVector<TPair<FRenderMaterialId, UInt32>> SurfaceIndices;
        TVector<FPTMeshInstance> Instances;
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingSceneExtractor.inl"

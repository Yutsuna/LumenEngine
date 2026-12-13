/**
 * @file PathTracingSceneChangeTracker.hpp
 * @brief Exact snapshot/asset-revision comparator gating path tracing BVH rebuilds.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Memory/Span.hpp>
#include <Rendering/RenderRecords.hpp>
#include <Templates/Vector.hpp>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @class FPTSceneChangeTracker
     * @brief Exact snapshot/asset-revision comparator gating BVH rebuilds.
     * @details Only what the BVH is built from is compared: the mesh records and the transform each one
     *          addresses. Transforms no mesh addresses (the camera actor, empty spatial actors) never change
     *          the traced scene: comparing them would rebuild the BVH and discard the accumulated history on
     *          every frame the camera moves.
     */
    class FPTSceneChangeTracker final
    {
    public:

        /** @brief Records the scene and returns whether it differs from the previous call (always true on the first). */
        [[nodiscard]] Bool Update ( TSpan<const FRenderMeshRecord> InMeshes,
                                    TSpan<const FRenderTransformRecord> InTransforms,
                                    UInt64 InAssetRevision ) noexcept;

    private:

        TVector<FRenderMeshRecord> CachedMeshes;
        TVector<FRenderTransformRecord> CachedMeshTransforms; /**< The transform addressed by each cached mesh. */
        UInt64 CachedAssetRevision = 0ULL;
        Bool bHasScene             = false;
    };

} // namespace PathTracing

} // namespace Lumen

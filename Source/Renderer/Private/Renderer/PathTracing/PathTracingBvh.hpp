/**
 * @file PathTracingBvh.hpp
 * @brief Pure-CPU flattening, BVH construction and ray queries for the path tracing pass.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Maths/Matrix.hpp>
#include <Maths/Ray.hpp>
#include <Maths/Vec.hpp>
#include <Memory/Span.hpp>
#include <Renderer/Frame/RenderAssetTypes.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

#include <Renderer/PathTracing/PathTracingConstants.hpp>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @struct FPTMeshInstance
     * @brief One borrowed geometry instance to flatten into the path tracing scene.
     * @details Object-space positions/normals/indices are borrowed for the duration of Build only.
     *          An empty Normals span makes the builder derive one face normal per triangle; authored
     *          smooth normals are transformed by the inverse-transpose rule. The world matrix is
     *          applied to both positions and normals, and a negative determinant flips the winding.
     */
    struct FPTMeshInstance final
    {
        FRenderGeometryId GeometryId;
        TSpan<const Maths::FVec3f> Positions;
        TSpan<const Maths::FVec3f> Normals{};
        TSpan<const UInt32> Indices;
        UInt32 SurfaceIndex   = 0U;
        Maths::FMat4x4f World = Maths::FMat4x4f::Identity();
    };

    /**
     * @struct FPTBuildOptions
     * @brief Bounded CPU build parameters; the defaults match the MVP shader traversal contract.
     */
    struct FPTBuildOptions final
    {
        UInt32 MaxTriangles      = 1U << 20U; /**< 1M triangles; tests lower this to stay device-free. */
        UInt32 MaxDepth          = MaxBvhDepth;
        UInt32 LeafTriangleCount = 4U;
    };

    /**
     * @struct FPTScene
     * @brief Packed scene buffers ready for verbatim SSBO upload.
     * @details Triangles and NormalIndices share one ordering: corner `Corner` of triangle `Triangle`
     *          reads `Normals[ NormalIndices[ 3U * Triangle + Corner ] ]`. Emissives reference the
     *          triangle index in this final (BVH-reordered) array.
     */
    struct FPTScene final
    {
        TVector<FPTBvhNode> Nodes{};
        TVector<FPTPackedTriangle> Triangles{};
        TVector<FPTPackedNormal> Normals{};
        TVector<UInt32> NormalIndices{};
        TVector<FPTPackedSurface> Surfaces{};
        TVector<FPTPackedEmissive> Emissives{};
        UInt32 FilteredTriangleCount = 0U;
        UInt32 Depth                 = 0U;
    };

    /**
     * @class FPTSceneBuilder
     * @brief Stateless builder turning borrowed mesh instances into one packed world-space scene.
     * @details All decisions are CPU-only and deterministic: non-finite or zero-area triangles are
     *          filtered before centroid sorting, normal deduplication uses the exact bit patterns of
     *          (position, normal) pairs (no hash, no collision), and the median split emits a
     *          depth-first tree whose right child is always `FirstChildOrTriangle + 1`.
     */
    class FPTSceneBuilder final
    {
    public:

        /**
         * @brief Flattens and packs one scene.
         * @param InMeshes Borrowed mesh instances; may be empty for an empty scene.
         * @param InSurfaces Authored surfaces; an empty span packs one default surface.
         * @param InOptions Capacity and traversal bounds.
         * @return A named `InvalidDesc`, `CapacityExceeded` or `DepthExceeded` error on failure.
         */
        [[nodiscard]] TExpected<FPTScene, FRendererError> Build ( TSpan<const FPTMeshInstance> InMeshes,
                                                                  TSpan<const FSurfaceDesc> InSurfaces,
                                                                  const FPTBuildOptions &InOptions = {} ) noexcept;
    };

    /**
     * @struct FPTRayHit
     * @brief One closest-hit record with the interpolated smooth world-space normal.
     */
    struct FPTRayHit final
    {
        UInt32 TriangleIndex = 0U;
        Float32 T            = 0.0F;
        Float32 U            = 0.0F;
        Float32 V            = 0.0F;
        Maths::FVec3f Normal{};
    };

    /**
     * @brief Traverses a packed scene with the same slab/triangle epsilon policy as the GLSL pass.
     * @details Uses a fixed 32-entry node stack mirroring the shader traversal; a nearest hit is
     *          returned with its barycentrics and interpolated normal. Non-finite rays miss.
     * @param InScene Packed scene to query.
     * @param InRay World-space ray.
     * @param InMinT Rejected hits below this distance (surface-offset policy of the caller).
     * @param InMaxT Slab clipping distance.
     * @param InDeterminantEpsilon Minimum absolute Moller-Trumbore determinant.
     */
    [[nodiscard]] TOptional<FPTRayHit> TraceRay ( const FPTScene &InScene,
                                                  const Maths::FRay3f &InRay,
                                                  Float32 InMinT,
                                                  Float32 InMaxT,
                                                  Float32 InDeterminantEpsilon = 1.0e-12F ) noexcept;

} // namespace PathTracing

} // namespace Lumen

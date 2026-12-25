/**
 * @file PathTracingBvh.hpp
 * @brief Pure-CPU flattening, BVH construction and ray queries for the path tracing pass.
 */

#pragma once

#include <Core/CoreTypes.hpp>
#include <Memory/Span.hpp>

#include <Maths/Matrix.hpp>
#include <Maths/Ray.hpp>
#include <Maths/Vec.hpp>

#include <Templates/Expected.hpp>
#include <Templates/Optional.hpp>
#include <Templates/Vector.hpp>

#include <Renderer/Frame/RenderAssetTypes.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @struct FPTMeshInstance
     * @brief One borrowed geometry instance to flatten into the path tracing scene.
     */
    struct FPTMeshInstance final
    {
        FRenderGeometryId GeometryId         = {};
        TSpan<const Maths::FVec3f> Positions = {};
        TSpan<const Maths::FVec3f> Normals   = {};
        TSpan<const UInt32> Indices          = {};
        UInt32 SurfaceIndex                  = 0U;
        Maths::FMat4x4f World                = Maths::FMat4x4f::Identity();
    };

    /**
     * @struct FPTBuildOptions
     * @brief Bounded CPU build parameters matching the GLSL traversal contract.
     */
    struct FPTBuildOptions final
    {
        UInt32 MaxTriangles      = 1U << 20U;
        UInt32 MaxDepth          = MaxBvhDepth;
        UInt32 LeafTriangleCount = 4U;

        [[nodiscard]] TExpected<void, FRendererError> Validate () const noexcept;
    };

    /**
     * @struct FPTScene
     * @brief Packed scene buffers ready for verbatim SSBO upload.
     */
    struct FPTScene final
    {
        TVector<FPTBvhNode> Nodes;
        TVector<FPTPackedTriangle> Triangles;
        TVector<FPTPackedNormal> Normals;
        TVector<UInt32> NormalIndices;
        TVector<Lighting::FPackedSurface> Surfaces;
        TVector<FPTPackedEmissive> Emissives;
        UInt32 FilteredTriangleCount = 0U;
        UInt32 Depth                 = 0U;
        Float32 EmissivePower        = 0.0F; /**< Sum over Emissives of area times emitted luminance. */

        /** @brief Smooth normal of triangle InTriangleIndex interpolated at hit barycentrics (InHit.U, InHit.V). */
        [[nodiscard]] Maths::FVec3f InterpolateNormal ( UInt32 InTriangleIndex,
                                                        const Maths::FTriangleHit3f &InHit ) const noexcept;
    };

    /**
     * @class FPTSceneBuilder
     * @brief Deterministic scene flattener and surface-area-heuristic BVH builder.
     */
    class FPTSceneBuilder final
    {
    public:

        /** @brief Flattens mesh instances, deduplicates vertex normals and builds the BVH. */
        [[nodiscard]] static TExpected<FPTScene, FRendererError> Build ( TSpan<const FPTMeshInstance> InMeshes,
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
        Maths::FVec3f Normal = {};
    };

    /** @brief CPU ray query matching the shader traversal contract. */
    [[nodiscard]] TOptional<FPTRayHit> TraceRay ( const FPTScene &InScene,
                                                  const Maths::FRay3f &InRay,
                                                  Float32 InMinT,
                                                  Float32 InMaxT,
                                                  Float32 InDeterminantEpsilon = Maths::Epsilon<Float32> ) noexcept;

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingBvh.inl"

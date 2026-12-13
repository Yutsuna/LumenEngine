/**
 * @file PathTracingBvhFlattener.hpp
 * @brief Validates and flattens mesh instances into world-space work triangles for the BVH builder.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Memory/Span.hpp>
#include <Templates/Expected.hpp>
#include <Templates/Vector.hpp>

#include <Renderer/PathTracing/Bvh/PathTracingBvh.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvhTriangle.hpp>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @class FPTBvhFlattener
     * @brief Appends the world-space triangles of the borrowed mesh instances to the work list.
     * @details Borrows the meshes and the output work list (no copies): validation and the triangle
     *          capacity check run before any triangle is appended, degenerate and non-finite
     *          triangles are filtered out (counted in FilteredCount) instead of emitted, and a
     *          mirrored world matrix (negative determinant) flips the winding back so the emitted
     *          triangle keeps the source facing.
     */
    class FPTBvhFlattener final
    {
    public:

        FPTBvhFlattener ( TSpan<const FPTMeshInstance> InMeshes,
                          USize InSurfaceCount,
                          UInt32 InMaxTriangles,
                          TVector<FPTBvhTriangle> &OutWork,
                          UInt32 &OutFilteredCount ) noexcept;

        FPTBvhFlattener ( const FPTBvhFlattener & )           = delete;
        FPTBvhFlattener &operator=( const FPTBvhFlattener & ) = delete;

        /**
         * @brief Validates the meshes, reserves the counted capacity, then appends every surviving triangle.
         * @return Failure on invalid mesh data, capacity overflow, or a dangling vertex index.
         */
        [[nodiscard]] TExpected<void, FRendererError> Flatten () noexcept;

    private:

        /** @brief Total source triangle count, or failure on the first invalid mesh or capacity overflow. */
        [[nodiscard]] TExpected<USize, FRendererError> CountAndValidate () const noexcept;

        /** @brief Transforms one indexed triangle into the work list, or counts it as filtered. */
        void AppendTransformedTriangle (
            const FPTMeshInstance &InMesh, Float32 InDeterminant, UInt32 InIndex0, UInt32 InIndex1, UInt32 InIndex2 ) noexcept;

        TSpan<const FPTMeshInstance> Meshes;
        USize SurfaceCount;
        UInt32 MaxTriangles;
        TVector<FPTBvhTriangle> &Work;
        UInt32 &FilteredCount;
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingBvhFlattener.inl"

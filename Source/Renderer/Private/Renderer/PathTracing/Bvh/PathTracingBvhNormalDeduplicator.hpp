/**
 * @file PathTracingBvhNormalDeduplicator.hpp
 * @brief Exact deduplication of the flattened per-corner normals of the BVH builder.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Templates/Vector.hpp>

#include <Renderer/PathTracing/Bvh/PathTracingBvh.hpp>
#include <Renderer/PathTracing/Bvh/PathTracingBvhTriangle.hpp>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @class FPTBvhNormalDeduplicator
     * @brief Emits the unique packed normals and rewrites each work triangle's corner indices to them.
     * @details Borrows the work triangles and the packed normal output (no copies). Deduplication is
     *          exact on (position bits, normal bits) via FPTBvhNormalKey: corners sharing a key share
     *          one packed normal, and the flat index carried through the sort keeps every corner
     *          mapped to its own unique entry.
     */
    class FPTBvhNormalDeduplicator final
    {
    public:

        FPTBvhNormalDeduplicator ( TVector<FPTBvhTriangle> &InOutWork, TVector<FPTPackedNormal> &OutNormals ) noexcept;

        FPTBvhNormalDeduplicator ( const FPTBvhNormalDeduplicator & )           = delete;
        FPTBvhNormalDeduplicator &operator=( const FPTBvhNormalDeduplicator & ) = delete;

        /** @brief Sorts the corner keys, appends the unique normals and rewrites every NormalKeys entry. */
        void Deduplicate () noexcept;

    private:

        TVector<FPTBvhTriangle> &Work;
        TVector<FPTPackedNormal> &Normals;
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingBvhNormalDeduplicator.inl"

/**
 * @file PathTracingBvhNormalDeduplicator.inl
 * @brief Inline implementation of the BVH normal deduplicator accessors.
 */

#pragma once

#include <Renderer/PathTracing/Bvh/PathTracingBvhNormalDeduplicator.hpp>

/**
 * Public
 */

inline Lumen::PathTracing::FPTBvhNormalDeduplicator::FPTBvhNormalDeduplicator ( TVector<FPTBvhTriangle> &InOutWork,
                                                                                TVector<FPTPackedNormal> &OutNormals ) noexcept
    : Work( InOutWork ), Normals( OutNormals )
{
    /* */
}

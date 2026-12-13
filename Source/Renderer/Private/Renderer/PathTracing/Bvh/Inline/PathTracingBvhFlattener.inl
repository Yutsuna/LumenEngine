/**
 * @file PathTracingBvhFlattener.inl
 * @brief Inline implementation of the BVH flattener accessors.
 */

#pragma once

#include <Renderer/PathTracing/Bvh/PathTracingBvhFlattener.hpp>

/**
 * Public
 */

inline Lumen::PathTracing::FPTBvhFlattener::FPTBvhFlattener ( TSpan<const FPTMeshInstance> InMeshes,
                                                              USize InSurfaceCount,
                                                              UInt32 InMaxTriangles,
                                                              TVector<FPTBvhTriangle> &OutWork,
                                                              UInt32 &OutFilteredCount ) noexcept
    : Meshes( InMeshes ), SurfaceCount( InSurfaceCount ), MaxTriangles( InMaxTriangles ), Work( OutWork ),
      FilteredCount( OutFilteredCount )
{
    /* */
}

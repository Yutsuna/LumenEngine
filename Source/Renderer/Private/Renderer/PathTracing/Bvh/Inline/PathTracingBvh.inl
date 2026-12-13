/**
 * @file PathTracingBvh.inl
 * @brief Inline implementation of the path tracing scene accessors.
 */

#pragma once

#include <Renderer/PathTracing/Bvh/PathTracingBvh.hpp>

/**
 * Public
 */

inline Lumen::Maths::FVec3f Lumen::PathTracing::FPTScene::InterpolateNormal ( const UInt32 InTriangleIndex,
                                                                              const Maths::FTriangleHit3f &InHit ) const noexcept
{
    const USize NormalBase       = 3ULL * static_cast<USize>( InTriangleIndex );
    const Maths::FVec3f &Normal0 = Normals[NormalIndices[NormalBase]].Normal;
    const Maths::FVec3f &Normal1 = Normals[NormalIndices[NormalBase + 1ULL]].Normal;
    const Maths::FVec3f &Normal2 = Normals[NormalIndices[NormalBase + 2ULL]].Normal;
    const Float32 Weight0        = 1.0F - InHit.U - InHit.V;
    const Maths::FVec3f Normal   = Normal0 * Weight0 + Normal1 * InHit.U + Normal2 * InHit.V;

    return Normal.NormalizeOr( Normal0 );
}

/**
 * @file PathTracingBvhTriangle.inl
 * @brief Inline implementation of the BVH work triangle.
 */

#pragma once

#include <Renderer/PathTracing/Bvh/PathTracingBvhTriangle.hpp>

/**
 * Public
 */

inline void Lumen::PathTracing::FPTBvhTriangle::ExtendBounds ( Maths::FAabb3f &InOutBounds ) const noexcept
{
    for ( USize Corner = 0ULL; Corner < 3ULL; ++Corner )
    {
        InOutBounds.Extend( Geometry.Vertices[Corner] );
    }
}

/* */

inline Lumen::PathTracing::FPTBvhNormalKey Lumen::PathTracing::FPTBvhTriangle::NormalKey ( const USize InCorner ) const noexcept
{
    LUMEN_ASSERT( InCorner < 3ULL );

    [[assume( InCorner < 3ULL )]];
    return FPTBvhNormalKey::Make( Geometry.Vertices[InCorner], Normals[InCorner] );
}

/* */

inline Lumen::PathTracing::FPTPackedTriangle Lumen::PathTracing::FPTBvhTriangle::Pack () const noexcept
{
    return FPTPackedTriangle{
        .Vertex0        = Geometry.Vertices[0],
        .SurfaceIndex   = SurfaceIndex,
        .Vertex1        = Geometry.Vertices[1],
        .PaddingVertex1 = 0.0F,
        .Vertex2        = Geometry.Vertices[2],
        .PaddingVertex2 = 0.0F,
    };
}

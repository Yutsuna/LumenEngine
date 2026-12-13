/**
 * @file RenderRecords.inl
 * @brief Inline implementation of render records.
 */

#pragma once

#include <Rendering/RenderRecords.hpp>

#include <cstring>

/**
 * Public
 */

/**
 * FRenderTransformRecord
 */

inline Lumen::Bool Lumen::FRenderTransformRecord::Equals ( const FRenderTransformRecord &Other ) const noexcept
{
    return ProxyId == Other.ProxyId and Flags == Other.Flags and
           std::memcmp( &WorldTransform, &Other.WorldTransform, sizeof( Lumen::Maths::FMat4x4f ) ) == 0;
}

/**
 * FRenderMeshRecord
 */

inline Lumen::Bool Lumen::FRenderMeshRecord::Equals ( const FRenderMeshRecord &Other ) const noexcept
{
    return ProxyId == Other.ProxyId and GeometryId == Other.GeometryId and MaterialId == Other.MaterialId and
           TransformIndex == Other.TransformIndex and Flags == Other.Flags;
}

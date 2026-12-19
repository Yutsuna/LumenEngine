/**
 * @file WorldTypes.inl
 * @brief Inline implementation of WorldTypes.hpp
 */

#pragma once

#include <World/WorldTypes.hpp>

/**
 * Public
 */

constexpr Lumen::FRenderSnapshotCapacities Lumen::FWorldRenderDesc::Resolve ( const USize InMaxActors ) const noexcept
{
    const USize ResolvedTransform = TransformCapacity != 0ULL ? TransformCapacity : InMaxActors;
    return {
        .TransformCapacity = ResolvedTransform,
        .MeshCapacity      = MeshCapacity != 0ULL ? MeshCapacity : ResolvedTransform,
        .CameraCapacity    = CameraCapacity != 0ULL ? CameraCapacity : 4ULL,
        .LightCapacity     = LightCapacity,
    };
}

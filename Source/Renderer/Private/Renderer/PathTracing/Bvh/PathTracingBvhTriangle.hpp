/**
 * @file PathTracingBvhTriangle.hpp
 * @brief Work triangle of the path tracing BVH builder: world geometry plus per-corner data.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Maths/Ray.hpp>
#include <Maths/Triangle.hpp>

#include <Renderer/PathTracing/Bvh/PathTracingBvhKeys.hpp>
#include <Renderer/PathTracing/PathTracingConstants.hpp>

namespace Lumen
{

namespace PathTracing
{

    /**
     * @struct FPTBvhTriangle
     * @brief One flattened world-space triangle with its smooth normals and surface, before packing.
     */
    struct FPTBvhTriangle final
    {
        Maths::FTriangle3f Geometry{};
        Maths::FVec3f Normals[3]{};
        UInt32 SurfaceIndex = 0U;
        UInt32 NormalKeys[3]{};

        /** @brief Grows InOutBounds so it also contains the three vertices. */
        void ExtendBounds ( Maths::FAabb3f &InOutBounds ) const noexcept;

        /** @brief Dedup key of corner InCorner, pairing its own vertex with its own normal. */
        [[nodiscard]] FPTBvhNormalKey NormalKey ( USize InCorner ) const noexcept;

        /** @brief Packed form emitted into the scene: vertices, surface index and zero padding. */
        [[nodiscard]] FPTPackedTriangle Pack () const noexcept;
    };

} // namespace PathTracing

} // namespace Lumen

#include "Inline/PathTracingBvhTriangle.inl"

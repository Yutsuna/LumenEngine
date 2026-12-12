/**
 * @file Ray.hpp
 * @brief Declaration of ray queries: AABB slab test and triangle intersection.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Maths/Matrix.hpp>
#include <Maths/Triangle.hpp>
#include <Maths/Vec.hpp>
#include <Templates/Optional.hpp>

namespace Lumen
{

namespace Maths
{

    /**
     * @struct FRay3f
     * @brief A parametric 3D ray: points Origin + t * Direction for t >= 0.
     */
    struct FRay3f final
    {
        FVec3f Origin{};
        FVec3f Direction{};
    };

    /**
     * @struct FAabb3f
     * @brief An axis-aligned bounding box in 3D, stored as its minimum and maximum corners.
     * @details The default-constructed box is the single point at the origin, so it is NOT an empty
     *          accumulator: seeding Extend() from a default box would silently pull the origin into the
     *          bounds. Use Empty() (or seed from a first point, as builders do) to accumulate points.
     */
    struct FAabb3f final
    {
        FVec3f Min{};
        FVec3f Max{};

        /**
         * @brief The empty box (Min = +inf, Max = -inf on every axis), ready for Extend() accumulation.
         * @details IntersectsRay never hits it. Center()/Extent() are meaningless on it (NaN / -inf).
         */
        [[nodiscard]] static constexpr FAabb3f Empty () noexcept;

        /**
         * @brief Grows the box so it also contains InPoint.
         * @param InPoint The point to enclose.
         */
        constexpr void Extend ( const FVec3f &InPoint ) noexcept;

        /** @return The box center, computed as Min * 0.5 + Max * 0.5 so finite corners never overflow. */
        [[nodiscard]] constexpr FVec3f Center () const noexcept;

        /** @return The per-axis size, Max - Min (negative on an axis the box does not cover). */
        [[nodiscard]] constexpr FVec3f Extent () const noexcept;
    };

    /**
     * @struct FTriangleHit3f
     * @brief One ray/triangle hit: ray parameter T and barycentric coordinates U, V.
     */
    struct FTriangleHit3f final
    {
        Float32 T = 0.0F;
        Float32 U = 0.0F;
        Float32 V = 0.0F;
    };

    /**
     * @brief Slab test of a ray against an axis-aligned bounding box, clipped at InMaxT.
     * @details Zero direction components take an explicit containment branch, never 0 * Inf.
     *          Policy for degenerate input: an empty/inverted box, a non-finite ray origin/direction or a
     *          non-finite InMaxT never hit (NaN comparisons must not leak phantom hits into traversals).
     * @param InBox The box to test.
     * @param InRay The ray to test.
     * @param InMaxT Largest accepted ray parameter; the hit interval is clipped to [0, InMaxT].
     * @return True when the clipped ray interval overlaps the box.
     */
    [[nodiscard]] constexpr Bool IntersectsRay ( const FAabb3f &InBox, const FRay3f &InRay, const Float32 InMaxT ) noexcept;

    /**
     * @brief Moller-Trumbore intersection of a ray with one triangle.
     * @details Hits require |determinant| >= InDeterminantEpsilon, barycentric U/V inside the
     *          triangle, and a strictly positive ray parameter. Callers apply their own minimum
     *          distance (surface offset) policy on the returned T. All acceptance checks are written
     *          inverted, so any NaN produced from non-finite input misses instead of hitting.
     * @param InRay The ray to test.
     * @param InVertex0 First triangle vertex.
     * @param InVertex1 Second triangle vertex.
     * @param InVertex2 Third triangle vertex.
     * @param InDeterminantEpsilon Determinants below this magnitude count as degenerate or coplanar.
     * @return The hit record, or empty when the ray misses.
     */
    [[nodiscard]] constexpr TOptional<FTriangleHit3f> IntersectRayTriangle ( const FRay3f &InRay,
                                                                             const FVec3f &InVertex0,
                                                                             const FVec3f &InVertex1,
                                                                             const FVec3f &InVertex2,
                                                                             const Float32 InDeterminantEpsilon ) noexcept;

    /**
     * @brief Moller-Trumbore intersection of a ray with a triangle.
     * @details Overload of the three-vertex form above, with the same acceptance policy; the three
     *          vertices are forwarded unchanged so the test lives in exactly one place.
     */
    [[nodiscard]] constexpr TOptional<FTriangleHit3f>
    IntersectRayTriangle ( const FRay3f &InRay, const FTriangle3f &InTriangle, const Float32 InDeterminantEpsilon ) noexcept;

    /**
     * @brief Transforms an axis-aligned bounding box by a 4x4 matrix, returning the tight world-space box.
     * @details Transforms the 8 corners as points and re-accumulates them; an empty input box stays empty.
     *          Replaces the former four-out-parameter TransformAABB in Matrix.hpp.
     * @param InBox The box to transform.
     * @param InTransform The transform to apply.
     * @return The transformed axis-aligned bounding box.
     */
    [[nodiscard]] constexpr FAabb3f TransformAABB ( const FAabb3f &InBox, const FMat4x4f &InTransform ) noexcept;

} // namespace Maths

} // namespace Lumen

#include "Inline/Ray.inl"

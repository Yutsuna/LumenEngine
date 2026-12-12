/**
 * @file Triangle.hpp
 * @brief Declaration of the Triangle template: three 3D vertices and their derived quantities.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Concepts/Numeric.hpp>

#include <Maths/Vec.hpp>

namespace Lumen
{

namespace Maths
{

    /**
     * @struct TTriangle
     * @brief A triangle: three vertices in counter-clockwise order, as a plain aggregate of TVec<Type, 3>.
     * @details Pure geometry with no notion of mesh, material or storage: builders compose it (the path
     *          tracing work triangle embeds an FTriangle3f next to its per-corner data) instead of
     *          re-deriving centroid, face normal and area formulas at every call site. Integral
     *          instantiations follow TVec arithmetic (wraparound on overflow; Centroid truncates).
     * @tparam Type The scalar type (Float32, Float64, Int32, UInt32...)
     */
    template <typename Type>
        requires Lumen::Concepts::CIsArithmetic<Type>
    struct TTriangle final
    {
        using VertexType = TVec<Type, 3>;

        VertexType Vertices[3]{};

        constexpr Bool operator==( const TTriangle &Other ) const noexcept;
        constexpr Bool operator!=( const TTriangle &Other ) const noexcept;

        /** @brief Vertex access by index (0, 1 or 2). Unchecked in release (asserted in debug), like TVec::operator[]. */
        constexpr VertexType &operator[]( USize Index ) noexcept;
        constexpr const VertexType &operator[]( USize Index ) const noexcept;

        /** @brief Mean of the three vertices: sum scaled by 1/3 in floating point, truncated division in integral types. */
        [[nodiscard]] constexpr VertexType Centroid () const noexcept;

        /**
         * @brief Unnormalized geometric normal (Vertices[1] - Vertices[0]) x (Vertices[2] - Vertices[0]).
         * @details Its direction follows the winding, its magnitude is twice the area, and it is exactly
         *          zero for coincident or collinear vertices. Callers normalize and apply their own
         *          degeneracy policy.
         */
        [[nodiscard]] constexpr VertexType FaceNormal () const noexcept;

        /** @brief Whether FaceNormal is exactly zero (coincident or collinear vertices); no epsilon is applied. */
        [[nodiscard]] constexpr Bool IsDegenerate () const noexcept;

        /** @brief Whether every vertex component is finite (always true for integral types) */
        [[nodiscard]] constexpr Bool IsFinite () const noexcept;

        /** @brief FaceNormal magnitude halved. Floating point only: an integral area cannot be represented exactly. */
        [[nodiscard]] constexpr Type Area () const noexcept
            requires Lumen::Concepts::CIsFloatingPoint<Type>;
    };

    using FTriangle3f = TTriangle<Float32>;
    using FTriangle3d = TTriangle<Float64>;
    using FTriangle3i = TTriangle<Int32>;
    using FTriangle3u = TTriangle<UInt32>;

} // namespace Maths

} // namespace Lumen

#include "Inline/Triangle.inl"

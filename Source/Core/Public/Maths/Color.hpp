/**
 * @file Color.hpp
 * @brief Straight RGBA color and its arithmetic.
 */

#pragma once

#include <Core/CoreTypes.hpp>

#include <Maths/Vec.hpp>

namespace Lumen
{

namespace Maths
{

    /**
     * @struct FColor
     * @brief RGBA color in [0, 1] with mixing, opacity, premultiplication and hexadecimal conversion helpers.
     * @details Straight by default; Premultiplied() returns the form the overlay pipeline blends with. Derives
     *          from FVec4f so it binds to the APIs that take a vector; the R, G, B and A aliases come from the
     *          vector storage.
     */
    struct FColor final : public FVec4f
    {
        constexpr FColor () noexcept;
        constexpr FColor ( Float32 InRed, Float32 InGreen, Float32 InBlue, Float32 InAlpha = 1.0F ) noexcept;

        /** @brief The color at InT, from zero (InFrom) to one (InTo). */
        [[nodiscard]] static constexpr FColor Mix ( const FColor &InFrom, const FColor &InTo, Float32 InT ) noexcept;

        /** @return This color with its alpha replaced by InAlpha. */
        [[nodiscard]] constexpr FColor WithAlpha ( Float32 InAlpha ) const noexcept;

        /** @return This color premultiplied: RGB scaled by alpha, alpha unchanged. */
        [[nodiscard]] constexpr FColor Premultiplied () const noexcept;

        /** @brief Builds a color from a 0xRRGGBB integer; alpha is one. */
        [[nodiscard]] static constexpr FColor FromHex ( UInt32 InRGB ) noexcept;
    };

} // namespace Maths

} // namespace Lumen

#include "Inline/Color.inl"

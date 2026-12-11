/**
 * @file Scalar.hpp
 * @brief Scalar helpers of the Maths module: constants, min/max/clamp and elementary functions.
 */

#pragma once

#include <Core/CoreDefinitions.hpp>
#include <Core/CoreTypes.hpp>

#include <Concepts/Numeric.hpp>

#include <limits>
#include <numbers>

namespace Lumen
{

namespace Maths
{

    template <Lumen::Concepts::CIsFloatingPoint Type> inline constexpr Type Pi = std::numbers::pi_v<Type>;

    template <Lumen::Concepts::CIsFloatingPoint Type> inline constexpr Type TwoPi = Type{ 2 } * Pi<Type>;

    template <Lumen::Concepts::CIsFloatingPoint Type> inline constexpr Type HalfPi = Pi<Type> / Type{ 2 };

    template <Lumen::Concepts::CIsFloatingPoint Type> inline constexpr Type DegToRad = Pi<Type> / Type{ 180 };

    template <Lumen::Concepts::CIsFloatingPoint Type> inline constexpr Type RadToDeg = Type{ 180 } / Pi<Type>;

    template <typename Type> inline constexpr Type Epsilon = std::numeric_limits<Type>::epsilon();

    template <typename Type> inline constexpr Type MaxValue = std::numeric_limits<Type>::max();

    /** @brief Most negative finite value of Type (std::numeric_limits<Type>::lowest(), not min() which is the smallest positive
     * normal for floats). */
    template <typename Type> inline constexpr Type MinValue = std::numeric_limits<Type>::lowest();

    /**
     * @brief Absolute-tolerance comparison: |Fa - Fb| <= Tolerance.
     * @details The default tolerance is one machine epsilon, which is an *absolute* bound: near large magnitudes
     *          (1 ulp of 1000.0F is ~6.1e-5) adjacent values compare unequal. Pass a magnitude-scaled tolerance
     *          when comparing large values.
     */
    [[nodiscard]] constexpr LUMEN_FORCE_INLINE Bool IsEqual ( Float32 Fa,
                                                              Float32 Fb,
                                                              const Float32 Tolerance = Epsilon<Float32> ) noexcept;
    [[nodiscard]] constexpr LUMEN_FORCE_INLINE Bool IsEqual ( Float64 Fa,
                                                              Float64 Fb,
                                                              const Float64 Tolerance = Epsilon<Float64> ) noexcept;

    /** @brief Whether Value is neither NaN nor infinite. */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Bool IsFinite ( Type Value ) noexcept;

    template <typename Type> [[nodiscard]] constexpr Type Max ( Type A, Type B ) noexcept;
    template <typename Type> [[nodiscard]] constexpr Type Min ( Type A, Type B ) noexcept;
    template <typename Type> [[nodiscard]] constexpr Type Clamp ( Type V, Type Lo, Type Hi ) noexcept;

    /** @brief Wraps an angle in radians onto the canonical interval [-Pi, Pi). Non-finite inputs yield NaN. */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type WrapAngle ( Type Value ) noexcept;

    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Abs ( Type V ) noexcept;
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Sin ( Type V ) noexcept;
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Cos ( Type V ) noexcept;

    /**
     * @brief Two-argument arctangent of Y/X in (-Pi, Pi].
     * @details Atan2(±0, ±0) is defined as 0 by convention: std::atan2 already never returns NaN there, but it
     *          returns +Pi for a negative-zero X (atan2(+0, -0)); the convention maps every zero pair to 0.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Atan2 ( Type Y, Type X ) noexcept;
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Tan ( Type V ) noexcept;
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Exp ( Type V ) noexcept;

} // namespace Maths

} // namespace Lumen

#include "Inline/Scalar.inl"

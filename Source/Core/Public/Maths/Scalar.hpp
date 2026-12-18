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

    /**
     * @brief Pi constant for the given floating-point type.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> inline constexpr Type Pi = std::numbers::pi_v<Type>;

    /**
     * @brief 2 * Pi constant for the given floating-point type.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> inline constexpr Type TwoPi = Type{ 2 } * Pi<Type>;

    /**
     * @brief Pi / 2 constant for the given floating-point type.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> inline constexpr Type HalfPi = Pi<Type> / Type{ 2 };

    /**
     * @brief Degrees-to-radians conversion factor for the given floating-point type.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> inline constexpr Type DegToRad = Pi<Type> / Type{ 180 };

    /**
     * @brief Radians-to-degrees conversion factor for the given floating-point type.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> inline constexpr Type RadToDeg = Type{ 180 } / Pi<Type>;

    /**
     * @brief Epsilon value for the given floating-point type.
     */
    template <typename Type> inline constexpr Type Epsilon = std::numeric_limits<Type>::epsilon();

    /**
     * @brief Maximum value for the given floating-point type.
     */
    template <typename Type> inline constexpr Type MaxValue = std::numeric_limits<Type>::max();

    /**
     * @brief Most negative finite value of Type (std::numeric_limits<Type>::lowest(), not min() which is the smallest positive
     * normal for floats).
     */
    template <typename Type> inline constexpr Type MinValue = std::numeric_limits<Type>::lowest();

    /**
     * @brief Absolute-tolerance comparison: |Fa - Fb| <= Tolerance.
     */
    [[nodiscard]] constexpr LUMEN_FORCE_INLINE Bool IsEqual ( Float32 Fa,
                                                              Float32 Fb,
                                                              const Float32 Tolerance = Epsilon<Float32> ) noexcept;

    /**
     * @brief Absolute-tolerance comparison: |Fa - Fb| <= Tolerance.
     */
    [[nodiscard]] constexpr LUMEN_FORCE_INLINE Bool IsEqual ( Float64 Fa,
                                                              Float64 Fb,
                                                              const Float64 Tolerance = Epsilon<Float64> ) noexcept;

    /**
     * @brief Floor of the given value.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Floor ( Type V ) noexcept;

    /**
     * @brief Ceiling of the given value.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Ceil ( Type V ) noexcept;

    /**
     * @brief Square root of the given value.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Sqrt ( Type V ) noexcept;

    /**
     * @brief Whether Value is NaN.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Bool IsNaN ( Type V ) noexcept;

    /**
     * @brief Positive infinity of the given floating-point type.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Infinity () noexcept;

    /**
     * @brief Quiet NaN of the given floating-point type.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type QuietNaN () noexcept;

    /**
     * @brief Whether Value is neither NaN nor infinite.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Bool IsFinite ( Type Value ) noexcept;

    /**
     * @brief Bit pattern of a floating-point value with negative zero normalized to positive zero.
     */
    [[nodiscard]] constexpr UInt32 CanonicalFloatBits ( Float32 Value ) noexcept;

    /**
     * @brief Bit pattern of a floating-point value with negative zero normalized to positive zero.
     */
    [[nodiscard]] constexpr UInt64 CanonicalFloatBits ( Float64 Value ) noexcept;

    /**
     * @brief Maximum value of the given type.
     */
    template <typename Type> [[nodiscard]] constexpr Type Max ( Type A, Type B ) noexcept;

    /**
     * @brief Minimum value of the given type.
     */
    template <typename Type> [[nodiscard]] constexpr Type Min ( Type A, Type B ) noexcept;

    /**
     * @brief Clamps a value to the given range.
     */
    template <typename Type> [[nodiscard]] constexpr Type Clamp ( Type V, Type Lo, Type Hi ) noexcept;

    /**
     * @brief Wraps an angle in radians onto the canonical interval [-Pi, Pi). Non-finite inputs yield NaN.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type WrapAngle ( Type Value ) noexcept;

    /**
     * @brief Absolute value of the given number.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Abs ( Type V ) noexcept;

    /**
     * @brief Sine of the given angle.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Sin ( Type V ) noexcept;

    /**
     * @brief Cosine of the given angle.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Cos ( Type V ) noexcept;

    /**
     * @brief Two-argument arctangent of Y/X in (-Pi, Pi].
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Atan2 ( Type Y, Type X ) noexcept;

    /**
     * @brief Tangent of the given angle.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Tan ( Type V ) noexcept;

    /**
     * @brief Exponential function.
     */
    template <Lumen::Concepts::CIsFloatingPoint Type> [[nodiscard]] constexpr Type Exp ( Type V ) noexcept;

} // namespace Maths

} // namespace Lumen

#include "Inline/Scalar.inl"
